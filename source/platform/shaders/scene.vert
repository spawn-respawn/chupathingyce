#version 450
layout(location=0) in vec3 position;
layout(location=1) in vec2 uv;
layout(location=2) in uint rgb;
layout(location=3) in vec2 lightUV;
layout(location=4) in vec3 normal;
layout(location=5) in vec4 incident;
#ifdef SKIN
layout(location=6) in uvec4 joints;
layout(location=7) in vec4 weights;
#endif
layout(set=1,binding=0,std140) uniform Vertex {
    mat4 clip, relative;
    vec4 colorSky;
#ifdef SKIN
    mat4 palette[60];
#endif
};
layout(location=0) out vec2 st;
layout(location=1) out vec2 lm;
layout(location=2) out vec3 tint;
layout(location=3) out vec3 ray;
layout(location=4) out vec3 worldNormal;
layout(location=5) out vec4 direction;
void main() {
    vec4 p = vec4(position,1);
    vec3 n = normal;
#ifdef SKIN
    mat4 skin = mat4(0);
    for (int i=0;i<4;i++) skin += weights[i]*palette[joints[i]];
    p = skin*p;
    n = mat3(skin)*n;
#endif
    gl_Position = clip*p;
    if (colorSky.w>0) gl_Position.z = gl_Position.w*.99999;
    st = uv;
    lm = lightUV;
    tint = colorSky.rgb*vec3((rgb>>16)&255,(rgb>>8)&255,rgb&255)/255.;
    ray = (relative*p).xyz;
    worldNormal = transpose(inverse(mat3(relative)))*n;
    direction = incident;
}
