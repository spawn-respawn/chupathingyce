#include <metal_stdlib>
using namespace metal;
struct Vertex { packed_float3 position; float u,v; uint rgb; float lu,lv; packed_float3 normal; uchar4 incident; };
#include "world.metal"
struct DepthSample { float4 position [[position]]; float2 uv; };
vertex DepthSample shadow_vertex(uint id [[vertex_id]],const device Vertex *vertices [[buffer(0)]],
    constant float4x4 &clip [[buffer(1)]]) {
    Vertex v=vertices[id];
    return {clip*float4(float3(v.position),1),float2(v.u,v.v)};
}
fragment void shadow_cutout(DepthSample in [[stage_in]],texture2d<float> map [[texture(0)]],
    constant float &cutoff [[buffer(0)]]) {
    constexpr sampler s(address::repeat,filter::linear);
    if (map.sample(s,in.uv).a<cutoff) discard_fragment();
}
struct Raster { float4 position [[position]]; float2 uv; float3 tint; float2 lm; float3 ray, normal; float4 incident; };
struct Influence { uchar4 joint; float weight[4]; };
vertex DepthSample shadow_skin(uint id [[vertex_id]], const device Vertex *vertices [[buffer(0)]],
    constant float4x4 &clip [[buffer(1)]], const device Influence *weights [[buffer(3)]],
    constant float4x4 *palette [[buffer(4)]]) {
    Vertex v = vertices[id]; Influence w = weights[id];
    float4 p = float4(float3(v.position),1), deformed = 0;
    for (uint i=0; i<4; ++i) deformed += w.weight[i]*(palette[w.joint[i]]*p);
    return {clip*deformed,float2(v.u,v.v)};
}
struct Surface { float fog[6], motion[3], reflection[7], layers[2][6], sky, highlight[3], glow[15], curve[3]; };
Raster emit_vertex(Vertex v, float4 position, float3 normal, float3 color,
                   float4x4 clip, float4x4 relative, float sky) {
    uint c = v.rgb;
    float3 tint = float3((c>>16)&255, (c>>8)&255, c&255) / 255.0;
    float4 projected = clip * position;
    if (sky > 0) projected.z = projected.w * 0.99999;
    float3 a = relative[0].xyz, b = relative[1].xyz, d = relative[2].xyz;
    float3x3 cofactor(cross(b,d),cross(d,a),cross(a,b));
    return {projected, float2(v.u,v.v), tint*color, float2(v.lu,v.lv),
            (relative*position).xyz, sign(dot(a,cross(b,d)))*(cofactor*normal),float4(v.incident)/255.0};
}
vertex Raster project(uint index [[vertex_id]], const device Vertex *vertices [[buffer(0)]],
    constant float4x4 &clip [[buffer(1)]], constant packed_float3 &color [[buffer(2)]],
    constant float4x4 &relative [[buffer(5)]], constant float &sky [[buffer(6)]]) {
    Vertex v = vertices[index];
    return emit_vertex(v,float4(float3(v.position),1),float3(v.normal),float3(color),clip,relative,sky);
}
vertex Raster skin(uint index [[vertex_id]], const device Vertex *vertices [[buffer(0)]],
    constant float4x4 &clip [[buffer(1)]], constant packed_float3 &color [[buffer(2)]],
    const device Influence *weights [[buffer(3)]], constant float4x4 *palette [[buffer(4)]],
    constant float4x4 &relative [[buffer(5)]], constant float &sky [[buffer(6)]]) {
    Vertex v = vertices[index]; Influence w = weights[index];
    float4 p = float4(float3(v.position),1), n = float4(float3(v.normal),0);
    float4 deformed = 0; float3 normal = 0;
    for (uint i=0; i<4; ++i) {
        deformed += w.weight[i]*(palette[w.joint[i]]*p);
        normal += w.weight[i]*(palette[w.joint[i]]*n).xyz;
    }
    return emit_vertex(v,deformed,normal,float3(color),clip,relative,sky);
}
float2 atlas_uv(float3 r, float width) {
    float3 a = abs(r); float2 uv; uint face;
    if (a.x >= max(a.y,a.z)) {
        face = r.x>0 ? 0 : 1;
        uv = float2(r.x>0 ? -r.z : r.z,-r.y)/a.x;
    } else if (a.y >= a.z) {
        face = r.y>0 ? 2 : 3;
        uv = float2(r.x,r.y>0 ? r.z : -r.z)/a.y;
    } else {
        face = r.z>0 ? 4 : 5;
        uv = float2(r.z>0 ? r.x : -r.x,-r.y)/a.z;
    }
    float pad = 1.5/width;
    return (float2(face%3,face/3)+clamp(uv*.5+.5,pad,1.0-pad))/float2(3,2);
}
float4 layer(float4 base, float2 uv, float time, texture2d<float> map, constant float *p) {
    constexpr sampler s(address::repeat, filter::linear, mip_filter::linear);
    float4 sample = map.sample(s,uv*float2(p[0],p[1])+time*float2(p[2],p[3]));
    return float4(p[4]>0 ? base.rgb+sample.rgb : base.rgb*sample.rgb, p[5]>0 ? base.a*sample.a : base.a);
}
fragment float4 shade(Raster in [[stage_in]], texture2d<float> tiles [[texture(0)]],
    texture2d<float> light [[texture(1)]], texture2d<float> emission [[texture(2)]],
    texture2d<float> atlas [[texture(3)]], texture2d<float> first [[texture(4)]],
    texture2d<float> second [[texture(5)]], texture2d<float> specular [[texture(6)]], constant float *p [[buffer(0)]],
    texture2d<float> bump [[texture(7)]], depth2d<float> shadow [[texture(8)]],
    array<texture2d<float>,4> maps [[texture(9)]], constant float *program [[buffer(2)]],
    constant Lighting &lightData [[buffer(3)]], constant float *volume [[buffer(4)]], constant Surface &fx [[buffer(1)]]) {
    constexpr sampler s(address::repeat, filter::linear, mip_filter::linear);
    constexpr sampler clampUV(address::clamp_to_edge, filter::linear, mip_filter::linear);
    float time = p[7], angle = fx.motion[2]*time;
    float2 uv = in.uv;
    if (angle != 0) uv = float2x2(cos(angle),sin(angle),-sin(angle),cos(angle))*(uv-.5)+.5;
    uv += time*float2(fx.motion[0],fx.motion[1]);
    float4 base = tiles.sample(s,uv);
    if (p[9]>0) base = layer(base,in.uv,time,first,fx.layers[0]);
    if (p[10]>0) base = layer(base,in.uv,time,second,fx.layers[1]);
    if (program[2]==2) {
        float4 samples[4];
        for (int i=0;i<4;i++) {
            constant float *slot=program+4+i*24;
            samples[i]=maps[i].sample(s,in.uv*float2(slot[1],slot[2]));
        }
        base=samples[0];
        if (program[28]>0 || program[52]>0) {
            float4 detail = program[28]>0 ? samples[1] : samples[2];
            if (program[28]>0 && program[52]>0)
                detail=mix(samples[2],samples[1],program[3]>0 ? samples[2].a : base.a);
            base.rgb=detail_color(base.rgb,detail.rgb,program[7]);
        }
        if (program[76]>0) base.rgb=detail_color(base.rgb,samples[3].rgb,program[79]);
    } else if (p[12]>0) {
        float4 samples[4];
        for (int i=0;i<4;i++) samples[i]=sample_map(maps[i],in.uv,time,program+4+24*i);
        base=combine_maps(samples,program,time,in.tint);
    }
    float3 n = dot(in.normal,in.normal)>1e-10 ? normalize(in.normal) : float3(0,0,1);
    if (program[2]!=2 && program[3]>0) {
        float facing=saturate(abs(dot(n,in.ray))/max(length(in.ray),1e-6f));
        float fade=program[3]==2 ? facing : 1-facing;
        if (p[11]>0) base.rgb*=fade; else base.a*=fade;
    }
    float3 geometric=n;
    float3 tangentNormal=float3(0,0,1);
    if (p[13]>0) {
        float2 st=uv*float2(p[14],p[15]);
        tangentNormal=bump.sample(s,st).xyz*2-1;
        n=perturb(n,in.ray,st,tangentNormal);
    }
    float alpha = base.a*p[3];
    float3 rgb = base.rgb*in.tint;
    float3 baked = p[6]>0 ? light.sample(clampUV,in.lm).rgb : float3(1);
    float3 irradiance=baked;
    if (p[6]>0 && in.incident.w>0) {
        float3 direction=in.incident.xyz*2-1;
        direction*=rsqrt(max(dot(direction,direction),1e-12f));
        baked*=mix(1.f,saturate(dot(tangentNormal,direction)),in.incident.w);
    }
    if (fx.glow[1]>0) {
        constant float *g=fx.glow;
        float4 channels=emission.sample(s,uv*g[0]);
        float phase=fract(time/g[1]+g[2]);
        float rising=phase+.5f-channels.b;
        float ramp=rising>=.5f ? channels.a+.5f-phase : rising;
        float intensity=saturate(8*ramp*ramp-1);
        float3 pulse=saturate(float3(g[9],g[10],g[11])*intensity*intensity+float3(g[12],g[13],g[14]));
        baked=saturate(baked+channels.r*float3(g[3],g[4],g[5])+channels.g*float3(g[6],g[7],g[8])+channels.b*pulse);
    }
    rgb *= baked;
    if (fx.sky==0 && p[5]==0) rgb+=base.rgb*lit(in.ray+lightData.eye.xyz,n,lightData,shadow,time,p[6]>0);
    if (fx.glow[1]==0) rgb += emission.sample(s,uv).rgb*float3(p[0],p[1],p[2]);
    if (alpha < p[4]) discard_fragment();
    if (p[8]>0 && dot(in.normal,in.normal)>1e-10 && dot(in.ray,in.ray)>1e-10) {
        float3 normal = n, ray = normalize(in.ray);
        float3 r = reflect(ray,normal);
        float3 env = atlas.sample(clampUV,atlas_uv(r,float(atlas.get_width())),level(0)).rgb;
        constant float *c = fx.reflection;
        float facing=abs(dot(normal,ray));
        float3 head=float3(c[0],c[1],c[2]), edge=float3(c[3],c[4],c[5]);
        float mask=c[6]>0 ? base.a : specular.sample(s,uv,level(0)).a;
        if (fx.curve[0]>0 || fx.curve[1]>0) {
            float incidence=saturate(-dot(normal,float3(p[16],p[17],p[18])));
            float t=incidence*incidence;
            float strength=mix(fx.curve[1],fx.curve[0],t);
            if (fx.highlight[0]>0 && p[6]>0 && in.incident.w>0) {
                float3 incident=in.incident.xyz*2-1;
                float3 incoming=perturb(geometric,in.ray,uv,incident);
                float lobe=pow(saturate(dot(r,incoming)),fx.highlight[1]>0 ? 32.f : 8.f);
                float eyeZ=dot(geometric,ray);
                float edgeWeight=saturate(8.f*eyeZ*eyeZ)*saturate(8.f*incident.z*incident.z);
                float energy=saturate(dot(irradiance,float3(128.f/255.f)));
                float3 hue=saturate(mix(edge,head,facing)*energy*(fx.highlight[2]>0 ? 4.f : 2.f));
                rgb+=hue*(.5f*mask*lobe*edgeWeight*fx.highlight[0]);
            }
            float luminance=saturate(dot(irradiance,float3(128,176,80)/255.f));
            mask*=mix(fx.curve[2],1.f,luminance);
            rgb+=mix(env*env*env*env,env,mix(edge,head,t))*strength*mask;
        } else {
            rgb+=baked*env*mix(edge,head,facing)*mask;
        }
    }
    constant float *f = fx.fog;
    if (f[5]>0) {
        float density = f[5]*saturate((length(in.ray)-f[3])/(f[4]-f[3]));
        rgb = mix(rgb,p[11]>0 ? float3(0) : float3(f[0],f[1],f[2]),density);
    }
    if (volume[7]>0 && fx.sky==0) {
        float3 axis=float3(volume[0],volume[1],volume[2]);
        float start=volume[3]-dot(axis,lightData.eye.xyz);
        float end=start-dot(axis,in.ray);
        float depth=max(start,end);
        float portion=saturate(depth/max(abs(start-end),.00001f));
        float distance=length(in.ray)*portion;
        float density=volume[7]*saturate(distance/max(volume[8],.001f));
        if (volume[9]>0) density*=saturate(depth/volume[9]);
        float3 color=float3(volume[4],volume[5],volume[6]);
        rgb=mix(rgb,p[11]>0 ? float3(0) : color,saturate(density));
    }
    return float4(rgb,p[5]>0 ? alpha : 1.0);
}
