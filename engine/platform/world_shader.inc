/* Included in the Metal source string. Each program contains four UV records
 * and up to eight parallel RGB/alpha stages. No source code comes from assets. */
CHUPA_MSL(
float3 detail_color(float3 base,float3 detail,float mode) {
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
float curve(constant float *data,float time) {
    if (data[0]<2 || data[1]==0) return 0;
    return data[3]*wave(int(data[0]),time/data[1]+data[2]);
}
float4 sample_map(texture2d<float> image, float2 uv, float time, constant float *map) {
    if (map[0]==0) return float4(1);
    constexpr sampler s(address::repeat,filter::linear,mip_filter::linear);
    constexpr sampler nearest(address::repeat,filter::nearest);
    float angle = map[5]+curve(map+20,time);
    float2 center = float2(map[6],map[7]);
    uv *= float2(map[1],map[2]);
    uv = float2x2(cos(angle),sin(angle),-sin(angle),cos(angle))*(uv-center)+center;
    uv += float2(map[3]+curve(map+12,time),map[4]+curve(map+16,time));
    int flags=int(map[8]);
    float2 margin=.5/float2(image.get_width(),image.get_height());
    if (flags&2) uv.x=clamp(uv.x,margin.x,1-margin.x);
    if (flags&4) uv.y=clamp(uv.y,margin.y,1-margin.y);
    float4 value = flags&1 ? image.sample(nearest,uv) : image.sample(s,uv);
    return flags&8 ? value.aaaa : value;
}
float4 chicago(float4 a,float4 b,int op) {
    switch(op) {
        case 1: return b;
        case 2: return a*b;
        case 3: return saturate(2*a*b);
        case 4: return saturate(a+b);
        case 11: return mix(a,b,b.a);
        default: return a;
    }
}
float4 operand(thread float4 *reg, constant float *input) {
    int index = clamp(int(input[0]),0,24);
    float4 v = index<15 ? reg[index] : reg[index-10].aaaa;
    float4 x = saturate(v);
    switch(int(input[1])) {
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
void stage(thread float4 *r,thread float4 *next,constant float *cmd,bool alpha,bool mux) {
    float4 a = operand(r,cmd), b = operand(r,cmd+2);
    float4 c = operand(r,cmd+4), d = operand(r,cmd+6);
    float4 ab = cmd[9]>0 ? float4(dot(a.rgb,b.rgb)) : a*b;
    float4 cd = cmd[11]>0 ? float4(dot(c.rgb,d.rgb)) : c*d;
    float4 result[3] = {ab,cd,mux ? (r[11].a>=.5 ? cd : ab) : ab+cd};
    const int targets[9] = {0,11,12,9,10,5,6,7,8};
    for (int i=0;i<3;i++) {
        int dst = targets[clamp(int(cmd[8+i*2]),0,8)];
        if (!dst) continue;
        float4 value = result[i];
        if (cmd[13]==2) value *= 2;
        if (cmd[13]==3) value *= 4;
        value = clamp(value,-1.0,1.0);
        if (alpha) next[dst].a=value.b; else next[dst].rgb=value.rgb;
    }
}
float4 combine_maps(thread float4 *maps, constant float *program, float time, float3 tint) {
    int count = clamp(int(program[0]),1,4);
    if (program[2]>0) {
        float4 value = maps[0];
        for (int i=1;i<count;i++) {
            constant float *map = program+4+24*(i-1);
            value = float4(chicago(value,maps[i],int(map[9])).rgb,chicago(value,maps[i],int(map[10])).a);
        }
        return value;
    }
    if (program[1]<1) return maps[0];
    float4 r[15] = {float4(0),float4(1),float4(.5),float4(-1),float4(-.5),
        maps[0],maps[1],maps[2],maps[3],float4(tint,1),float4(1),maps[0],float4(0),float4(0),float4(0)};
    for (int i=0;i<min(8,int(program[1]));i++) {
        constant float *s = program+100+44*i;
        float phase = time/max(s[2],.001f);
        float factor = wave(int(s[1]),phase);
        r[13] = mix(float4(s[4],s[5],s[6],s[7]),float4(s[8],s[9],s[10],s[11]),factor);
        r[14] = float4(s[12],s[13],s[14],s[15]);
        float4 next[15];
        for(int j=0;j<15;j++) next[j]=r[j];
        stage(r,next,s+16,false,(int(s[0])&1)!=0);
        stage(r,next,s+30,true,(int(s[0])&2)!=0);
        for(int j=5;j<=12;j++) r[j]=next[j];
    }
    return saturate(r[11]);
}
float3 perturb(float3 n,float3 pos,float2 uv,float3 map) {
    float3 dx = dfdx(pos), dy = dfdy(pos);
    float2 u = dfdx(uv), v = dfdy(uv);
    float3 a = cross(dy,n), b = cross(n,dx);
    float3 t = a*u.x + b*v.x, bt = a*u.y + b*v.y;
    float scale = max(dot(t,t),dot(bt,bt));
    if (scale < 1e-14) return n;
    float3 bumped = (t*map.x+bt*map.y)*rsqrt(scale)+n*map.z;
    return dot(bumped,bumped)>1e-12 ? normalize(bumped) : n;
}
struct Lighting { float4x4 shadow; float4 eye; float4 sun; float4 sunlight; float4 points[32]; };
float3 lit(float3 pos,float3 n,constant Lighting &light,depth2d<float> shadow,float time,bool lightmapped) {
    float3 contribution = float3(0);
    if (!lightmapped && light.sun.w>0) {
        float3 projected = (light.shadow*float4(pos,1)).xyz;
        constexpr sampler compare(coord::normalized,address::clamp_to_edge,filter::linear,compare_func::less_equal);
        float visible = shadow.sample_compare(compare,projected.xy*float2(.5,-.5)+.5,projected.z-.001);
        contribution += light.sunlight.rgb*light.sun.w*visible*saturate(dot(n,light.sun.xyz));
    }
    for (int i=0;i<min(16,int(light.eye.w));i++) {
        float4 source = light.points[i*2], color = light.points[i*2+1];
        float3 delta = source.xyz-pos;
        float d = max(length(delta),.001);
        float falloff = saturate(1-d/max(.001f,source.w));
        float pulse = mix(1.0f,.65f+.35f*sin(time*4+source.x),color.a);
        contribution += color.rgb*(pulse*falloff*falloff*saturate(dot(n,delta/d)));
    }
    return contribution;
}
struct Particle { float4 position [[position]]; float2 uv; float4 color; };
float hash1(float x) {return fract(sin(x)*43758.5453);}
vertex Particle particles(uint id [[vertex_id]],constant float4x4 &clip [[buffer(0)]],constant float *v [[buffer(1)]]) {
    const float2 corners[6] = {float2(-1,-1),float2(1,-1),float2(1,1),float2(-1,-1),float2(1,1),float2(-1,1)};
    float seed = float(id/6)+v[13];
    float3 rand = float3(hash1(seed),hash1(seed+87),hash1(seed+938));
    float life = fract(rand.z+v[12]*max(.05f,abs(v[4]))*.1);
    float3 origin = float3(v[0],v[1],v[2]);
    float3 pos = origin + float3(rand.xy-.5,life)*float3(.8,.8,1.8);
    if (v[11]>0) pos = origin+float3(rand.xy-.5,.5-life)*14;
    float4 p = clip*float4(pos,1);
    float2 corner = corners[id%6];
    p.xy += corner*v[3]*float2(v[14],1);
    return {p,corner*.5+.5,float4(v[5],v[6],v[7],v[8]*sin(life*3.14159))};
}
fragment float4 particle_color(Particle in [[stage_in]],texture2d<float> sprite [[texture(0)]]) {
    constexpr sampler s(address::clamp_to_edge,filter::linear);
    return sprite.sample(s,in.uv)*in.color;
}
)
