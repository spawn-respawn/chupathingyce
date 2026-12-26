#version 450
layout(location=0) in vec2 st;
layout(location=1) in vec2 lm;
layout(location=2) in vec3 tint;
layout(location=3) in vec3 ray;
layout(location=4) in vec3 worldNormal;
layout(location=5) in vec4 incidentData;
layout(location=0) out vec4 outColor;
layout(set=2,binding=0) uniform sampler2D tiles;
layout(set=2,binding=1) uniform sampler2D light;
layout(set=2,binding=2) uniform sampler2D emission;
layout(set=2,binding=3) uniform sampler2D atlas;
layout(set=2,binding=4) uniform sampler2D first;
layout(set=2,binding=5) uniform sampler2D second;
layout(set=2,binding=6) uniform sampler2D specular;
layout(set=2,binding=7) uniform sampler2D bump;
layout(set=2,binding=8) uniform sampler2DShadow shadow;
layout(set=2,binding=9) uniform sampler2D map0;
layout(set=2,binding=10) uniform sampler2D map1;
layout(set=2,binding=11) uniform sampler2D map2;
layout(set=2,binding=12) uniform sampler2D map3;
struct Lighting { mat4 shadow; vec4 eye, sun, sunlight, points[32]; };
layout(set=3,binding=0,std140) uniform Material {
    Lighting lightData;
    vec4 params[5], surface[13], fogVolume[3], stages[113];
};
// The source records are packed floats; std140 scalar arrays would use 16-byte strides.
float P(int i) { return params[i/4][i%4]; }
float F(int i) { return surface[i/4][i%4]; }
float V(int i) { return fogVolume[i/4][i%4]; }
float S(int i) { return stages[i/4][i%4]; }
#define saturate(v) clamp(v,0.,1.)

/* Each program contains four UV records
 * and up to eight parallel RGB/alpha stages. No source code comes from assets. */
vec3 detail_color(vec3 base,vec3 detail,float mode) {
    if (mode==1) return saturate(2*base*detail);
    if (mode==2) return saturate(base+2*detail-1);
    return base*detail;
}
float wave(int mode,float phase) {
    float t = fract(phase);
    float seed = floor(phase);
    float noise = fract(sin(seed*12.9898+78.233)*43758.5453);
    switch(mode) {
        case 1: return 0;
        case 2: return .5-.5*cos(phase*6.2831853);
        case 6: return t;
        case 7: return fract(phase+.15*sin(phase));
        case 8: return fract(sin(phase*100.0)*43758.5453);
        case 9: return noise;
        case 10: return mix(noise,fract(sin((seed+1)*12.9898+78.233)*43758.5453),smoothstep(0.f,1.f,t));
        case 11: return noise>.8 ? (1-t)*noise : 0;
        default: return 1;
    }
}
float curve(int data,float time) {
    if (S(data+0)<2 || S(data+1)==0) return 0;
    return S(data+3)*wave(int(S(data+0)),time/S(data+1)+S(data+2));
}
vec4 sample_map(sampler2D image, vec2 uv, float time, int map) {
    if (S(map+0)==0) return vec4(1);
    float angle = S(map+5)+curve(map+20,time);
    vec2 center = vec2(S(map+6),S(map+7));
    uv *= vec2(S(map+1),S(map+2));
    uv = mat2(cos(angle),sin(angle),-sin(angle),cos(angle))*(uv-center)+center;
    uv += vec2(S(map+3)+curve(map+12,time),S(map+4)+curve(map+16,time));
    int flags=int(S(map+8));
    vec2 margin=.5/vec2(textureSize(image,0));
    if ((flags&2)!=0) uv.x=clamp(uv.x,margin.x,1-margin.x);
    if ((flags&4)!=0) uv.y=clamp(uv.y,margin.y,1-margin.y);
    vec4 value = (flags&1)!=0 ? texelFetch(image,ivec2(fract(uv)*textureSize(image,0)),0) : texture(image,uv);
    return (flags&8)!=0 ? value.aaaa : value;
}
vec4 chicago(vec4 a,vec4 b,int op) {
    switch(op) {
        case 1: return b;
        case 2: return a*b;
        case 3: return saturate(2*a*b);
        case 4: return saturate(a+b);
        case 11: return mix(a,b,b.a);
        default: return a;
    }
}
vec4 operand(vec4 reg[15], int arg) {
    int index = clamp(int(S(arg+0)),0,24);
    vec4 v = index<15 ? reg[index] : reg[index-10].aaaa;
    vec4 x = saturate(v);
    switch(int(S(arg+1))) {
        case 1: return 1-x;
        case 2: return 2*x-1;
        case 3: return 1-2*x;
        case 4: return x-.5;
        case 5: return .5-x;
        case 6: return v;
        case 7: return -v;
        default: return x;
    }
}
void stage(vec4 r[15],inout vec4 next[15],int cmd,bool alpha,bool mux) {
    vec4 a = operand(r,cmd), b = operand(r,cmd+2);
    vec4 c = operand(r,cmd+4), d = operand(r,cmd+6);
    vec4 ab = S(cmd+9)>0 ? vec4(dot(a.rgb,b.rgb)) : a*b;
    vec4 cd = S(cmd+11)>0 ? vec4(dot(c.rgb,d.rgb)) : c*d;
    vec4 result[3] = {ab,cd,mux ? (r[11].a>=.5 ? cd : ab) : ab+cd};
    const int targets[9] = {0,11,12,9,10,5,6,7,8};
    for (int i=0;i<3;i++) {
        int dst = targets[clamp(int(S(cmd+8+i*2)),0,8)];
        if (dst==0) continue;
        vec4 value = result[i];
        if (S(cmd+13)==2) value *= 2;
        if (S(cmd+13)==3) value *= 4;
        value = clamp(value,-1.0,1.0);
        if (alpha) next[dst].a=value.b; else next[dst].rgb=value.rgb;
    }
}
vec4 combine_maps(vec4 maps[4], float time, vec3 tint) {
    int count = clamp(int(S(0)),1,4);
    if (S(2)>0) {
        vec4 value = maps[0];
        for (int i=1;i<count;i++) {
            int map = 4+24*(i-1);
            value = vec4(chicago(value,maps[i],int(S(map+9))).rgb,chicago(value,maps[i],int(S(map+10))).a);
        }
        return value;
    }
    if (S(1)<1) return maps[0];
    vec4 r[15] = {vec4(0),vec4(1),vec4(.5),vec4(-1),vec4(-.5),
        maps[0],maps[1],maps[2],maps[3],vec4(tint,1),vec4(1),maps[0],vec4(0),vec4(0),vec4(0)};
    for (int i=0;i<min(8,int(S(1)));i++) {
        int s = 100+44*i;
        float phase = time/max(S(s+2),.001f);
        float factor = wave(int(S(s+1)),phase);
        r[13] = mix(vec4(S(s+4),S(s+5),S(s+6),S(s+7)),vec4(S(s+8),S(s+9),S(s+10),S(s+11)),factor);
        r[14] = vec4(S(s+12),S(s+13),S(s+14),S(s+15));
        vec4 next[15];
        for(int j=0;j<15;j++) next[j]=r[j];
        stage(r,next,s+16,false,(int(S(s+0))&1)!=0);
        stage(r,next,s+30,true,(int(S(s+0))&2)!=0);
        for(int j=5;j<=12;j++) r[j]=next[j];
    }
    return saturate(r[11]);
}
vec3 perturb(vec3 n,vec3 pos,vec2 uv,vec3 map) {
    vec3 dx = dFdx(pos), dy = dFdy(pos);
    vec2 u = dFdx(uv), v = dFdy(uv);
    vec3 a = cross(dy,n), b = cross(n,dx);
    vec3 t = a*u.x + b*v.x, bt = a*u.y + b*v.y;
    float scale = max(dot(t,t),dot(bt,bt));
    if (scale < 1e-14) return n;
    vec3 bumped = (t*map.x+bt*map.y)*inversesqrt(scale)+n*map.z;
    return dot(bumped,bumped)>1e-12 ? normalize(bumped) : n;
}
vec3 lit(vec3 pos,vec3 n,Lighting light,float time,bool lightmapped) {
    vec3 contribution = vec3(0);
    if (!lightmapped && light.sun.w>0) {
        vec3 projected = (light.shadow*vec4(pos,1)).xyz;
            float visible = texture(shadow,vec3(projected.xy*vec2(.5,-.5)+.5,projected.z-.001));
        contribution += light.sunlight.rgb*light.sun.w*visible*saturate(dot(n,light.sun.xyz));
    }
    for (int i=0;i<min(16,int(light.eye.w));i++) {
        vec4 source = light.points[i*2], color = light.points[i*2+1];
        vec3 delta = source.xyz-pos;
        float d = max(length(delta),.001);
        float falloff = saturate(1-d/max(.001f,source.w));
        float pulse = mix(1.0f,.65f+.35f*sin(time*4+source.x),color.a);
        contribution += color.rgb*(pulse*falloff*falloff*saturate(dot(n,delta/d)));
    }
    return contribution;
}
vec2 atlas_uv(vec3 r, float width) {
    vec3 a = abs(r); vec2 uv; int face;
    if (a.x >= max(a.y,a.z)) {
        face = r.x>0 ? 0 : 1;
        uv = vec2(r.x>0 ? -r.z : r.z,-r.y)/a.x;
    } else if (a.y >= a.z) {
        face = r.y>0 ? 2 : 3;
        uv = vec2(r.x,r.y>0 ? r.z : -r.z)/a.y;
    } else {
        face = r.z>0 ? 4 : 5;
        uv = vec2(r.z>0 ? r.x : -r.x,-r.y)/a.z;
    }
    float pad = 1.5/width;
    return (vec2(face%3,face/3)+clamp(uv*.5+.5,pad,1.0-pad))/vec2(3,2);
}
vec4 layer(vec4 base, vec2 uv, float time, sampler2D map, int offset) {
    vec4 layerValue = texture(map,uv*vec2(F(offset+0),F(offset+1))+time*vec2(F(offset+2),F(offset+3)));
    return vec4(F(offset+4)>0 ? base.rgb+layerValue.rgb : base.rgb*layerValue.rgb, F(offset+5)>0 ? base.a*layerValue.a : base.a);
}
void main() {
    float time = P(7), angle = F(8)*time;
    vec2 uv = st;
    if (angle != 0) uv = mat2(cos(angle),sin(angle),-sin(angle),cos(angle))*(uv-.5)+.5;
    uv += time*vec2(F(6),F(7));
    vec4 base = texture(tiles,uv);
    if (P(9)>0) base = layer(base,st,time,first,16);
    if (P(10)>0) base = layer(base,st,time,second,22);
    if (S(2)==2) {
        vec4 samples[4];
        samples[0]=texture(map0,st*vec2(S(5),S(6)));
        samples[1]=texture(map1,st*vec2(S(29),S(30)));
        samples[2]=texture(map2,st*vec2(S(53),S(54)));
        samples[3]=texture(map3,st*vec2(S(77),S(78)));
        base=samples[0];
        if (S(28)>0 || S(52)>0) {
            vec4 detail = S(28)>0 ? samples[1] : samples[2];
            if (S(28)>0 && S(52)>0)
                detail=mix(samples[2],samples[1],S(3)>0 ? samples[2].a : base.a);
            base.rgb=detail_color(base.rgb,detail.rgb,S(7));
        }
        if (S(76)>0) base.rgb=detail_color(base.rgb,samples[3].rgb,S(79));
    } else if (P(12)>0) {
        vec4 samples[4];
        samples[0]=sample_map(map0,st,time,4);
        samples[1]=sample_map(map1,st,time,28);
        samples[2]=sample_map(map2,st,time,52);
        samples[3]=sample_map(map3,st,time,76);
        base=combine_maps(samples,time,tint);
    }
    vec3 n = dot(worldNormal,worldNormal)>1e-10 ? normalize(worldNormal) : vec3(0,0,1);
    if (S(2)!=2 && S(3)>0) {
        float facing=saturate(abs(dot(n,ray))/max(length(ray),1e-6f));
        float fade=S(3)==2 ? facing : 1-facing;
        if (P(11)>0) base.rgb*=fade; else base.a*=fade;
    }
    vec3 geometric=n;
    vec3 tangentNormal=vec3(0,0,1);
    if (P(13)>0) {
        vec2 st=uv*vec2(P(14),P(15));
        tangentNormal=texture(bump,st).xyz*2-1;
        n=perturb(n,ray,st,tangentNormal);
    }
    float alpha = base.a*P(3);
    vec3 rgb = base.rgb*tint;
    vec3 baked = P(6)>0 ? texture(light,lm).rgb : vec3(1);
    vec3 irradiance=baked;
    if (P(6)>0 && incidentData.w>0) {
        vec3 direction=incidentData.xyz*2-1;
        direction*=inversesqrt(max(dot(direction,direction),1e-12f));
        baked*=mix(1.f,saturate(dot(tangentNormal,direction)),incidentData.w);
    }
    if (F(33)>0) {
        int g=32;
        vec4 channels=texture(emission,uv*F(g+0));
        float phase=fract(time/F(g+1)+F(g+2));
        float rising=phase+.5f-channels.b;
        float ramp=rising>=.5f ? channels.a+.5f-phase : rising;
        float intensity=saturate(8*ramp*ramp-1);
        vec3 pulse=saturate(vec3(F(g+9),F(g+10),F(g+11))*intensity*intensity+vec3(F(g+12),F(g+13),F(g+14)));
        baked=saturate(baked+channels.r*vec3(F(g+3),F(g+4),F(g+5))+channels.g*vec3(F(g+6),F(g+7),F(g+8))+channels.b*pulse);
    }
    rgb *= baked;
    if (F(28)==0 && P(5)==0) rgb+=base.rgb*lit(ray+lightData.eye.xyz,n,lightData,time,P(6)>0);
    if (F(33)==0) rgb += texture(emission,uv).rgb*vec3(P(0),P(1),P(2));
    if (alpha < P(4)) discard;
    if (P(8)>0 && dot(worldNormal,worldNormal)>1e-10 && dot(ray,ray)>1e-10) {
        vec3 normal = n, viewRay = normalize(ray);
        vec3 r = reflect(viewRay,normal);
        vec3 env = textureLod(atlas,atlas_uv(r,float(textureSize(atlas,0).x)),0).rgb;
        int c = 9;
        float facing=abs(dot(normal,viewRay));
        vec3 head=vec3(F(c+0),F(c+1),F(c+2)), edge=vec3(F(c+3),F(c+4),F(c+5));
        float mask=F(c+6)>0 ? base.a : textureLod(specular,uv,0).a;
        if (F(47)>0 || F(48)>0) {
            float incidence=saturate(-dot(normal,vec3(P(16),P(17),P(18))));
            float t=incidence*incidence;
            float strength=mix(F(48),F(47),t);
            if (F(29)>0 && P(6)>0 && incidentData.w>0) {
                vec3 incident=incidentData.xyz*2-1;
                vec3 incoming=perturb(geometric,ray,uv,incident);
                float lobe=pow(saturate(dot(r,incoming)),F(30)>0 ? 32.f : 8.f);
                float eyeZ=dot(geometric,viewRay);
                float edgeWeight=saturate(8.f*eyeZ*eyeZ)*saturate(8.f*incident.z*incident.z);
                float energy=saturate(dot(irradiance,vec3(128.f/255.f)));
                vec3 hue=saturate(mix(edge,head,facing)*energy*(F(31)>0 ? 4.f : 2.f));
                rgb+=hue*(.5f*mask*lobe*edgeWeight*F(29));
            }
            float luminance=saturate(dot(irradiance,vec3(128,176,80)/255.f));
            mask*=mix(F(49),1.f,luminance);
            rgb+=mix(env*env*env*env,env,mix(edge,head,t))*strength*mask;
        } else {
            rgb+=baked*env*mix(edge,head,facing)*mask;
        }
    }
    int f = 0;
    if (F(f+5)>0) {
        float density = F(f+5)*saturate((length(ray)-F(f+3))/(F(f+4)-F(f+3)));
        rgb = mix(rgb,P(11)>0 ? vec3(0) : vec3(F(f+0),F(f+1),F(f+2)),density);
    }
    if (V(7)>0 && F(28)==0) {
        vec3 axis=vec3(V(0),V(1),V(2));
        float start=V(3)-dot(axis,lightData.eye.xyz);
        float end=start-dot(axis,ray);
        float depth=max(start,end);
        float portion=saturate(depth/max(abs(start-end),.00001f));
        float distance=length(ray)*portion;
        float density=V(7)*saturate(distance/max(V(8),.001f));
        if (V(9)>0) density*=saturate(depth/V(9));
        vec3 color=vec3(V(4),V(5),V(6));
        rgb=mix(rgb,P(11)>0 ? vec3(0) : color,saturate(density));
    }
    outColor = vec4(rgb,P(5)>0 ? alpha : 1.0);
}
