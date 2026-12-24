#version 300 es
precision highp float;
layout(location=0) in vec3 aPosition;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec2 aUv;
layout(location=3) in mat4 aModel;
layout(location=7) in vec3 aTint;
uniform mat4 uViewProjection;
uniform mat4 uLightProjection;
out vec3 vPosition;
out vec3 vNormal;
out vec2 vUv;
out vec3 vTint;
out vec4 vShadow;
void main() {
    vec4 world=aModel*vec4(aPosition,1.0);
    mat3 m=mat3(aModel);
    vec3 scaleSquared=vec3(dot(m[0],m[0]),dot(m[1],m[1]),dot(m[2],m[2]));
    vNormal=normalize(m*(aNormal/scaleSquared));
    vPosition=world.xyz;
    vUv=aUv;
    vTint=aTint;
    vShadow=uLightProjection*world;
    gl_Position=uViewProjection*world;
}
