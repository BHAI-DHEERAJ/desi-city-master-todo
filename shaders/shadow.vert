#version 300 es
precision highp float;
layout(location=0) in vec3 aPosition;
layout(location=3) in mat4 aModel;
uniform mat4 uLightProjection;
void main() { gl_Position=uLightProjection*aModel*vec4(aPosition,1.0); }
