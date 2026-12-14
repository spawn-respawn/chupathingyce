#version 450
layout(set=1,binding=0,std140) uniform Particle {
    mat4 clip;
    vec4 originSize, speedRGB, emitter, animation;
};
layout(location=0) out vec2 uv;
layout(location=1) out vec4 color;
float hash1(float x) { return fract(sin(x)*43758.5453); }
void main() {
    const vec2 corners[6] = {vec2(-1,-1),vec2(1,-1),vec2(1,1),vec2(-1,-1),vec2(1,1),vec2(-1,1)};
    float seed = float(gl_VertexIndex/6)+animation.y;
    vec3 random = vec3(hash1(seed),hash1(seed+87),hash1(seed+938));
    float life = fract(random.z+animation.x*max(.05,abs(speedRGB.x))*.1);
    vec3 offset = vec3(random.xy-.5,life)*vec3(.8,.8,1.8);
    if (emitter.w>0) offset = vec3(random.xy-.5,.5-life)*14;
    vec2 corner = corners[gl_VertexIndex%6];
    gl_Position = clip*vec4(originSize.xyz+offset,1);
    gl_Position.xy += corner*originSize.w*vec2(animation.z,1);
    uv = corner*.5+.5;
    color = vec4(speedRGB.yzw,emitter.x*sin(life*3.14159));
}
