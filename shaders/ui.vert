#version 300 es
layout(location=0) in vec2 aPosition;
uniform vec2 uViewport;
void main() {
    gl_Position=vec4(aPosition.x/uViewport.x*2.0-1.0,1.0-aPosition.y/uViewport.y*2.0,0.0,1.0);
}
