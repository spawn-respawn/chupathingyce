#version 450
layout(location=0) in vec2 uv;
layout(location=1) in vec4 color;
layout(location=0) out vec4 outColor;
layout(set=2,binding=0) uniform sampler2D sprite;
void main() {
    outColor = texture(sprite,uv)*color;
}
