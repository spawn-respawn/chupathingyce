#version 450
layout(location=0) in vec2 st;
layout(set=2,binding=0) uniform sampler2D tiles;
layout(set=3,binding=0,std140) uniform Shadow { vec4 cutoff; };
void main() {
    if (texture(tiles,st).a < cutoff.x) discard;
}
