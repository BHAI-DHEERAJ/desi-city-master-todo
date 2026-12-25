#version 300 es
precision highp float;
layout(location=0) in vec3 aPosition;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec2 aUv;
layout(location=3) in mat4 aModel;
layout(location=7) in vec3 aTint;
layout(location=8) in vec3 aColor;
layout(location=9) in vec2 aMotion;
layout(location=10) in float aJoint;
layout(location=11) in float aWeight;
layout(location=12) in vec2 aPose;
uniform mat4 uViewProjection;
uniform mat4 uLightProjection;
out vec3 vPosition;
out vec3 vNormal;
out vec2 vUv;
out vec3 vTint;
out vec3 vPalette;
out float vLocalY;
out vec4 vShadow;
void animate(inout vec3 p,inout vec3 n) {
    float signAngle=(aJoint<1.5 || aJoint>3.5)?1.0:-1.0;
    float amplitude=aPose.x==1.0?0.82:0.45;
    float angle=signAngle*sin(aMotion.x)*amplitude*aMotion.y*aWeight;
    if(aPose.x==2.0) angle=0.0;
    if(aPose.x==3.0) {
        float lift=sin(3.14159265*clamp(aPose.y/0.85,0.0,1.0));
        angle=(aJoint<2.5?0.28:0.65)*lift*aWeight;
    }
    if(aPose.x==4.0) angle=(aJoint<2.5?0.95:0.70)*aWeight;
    if(aJoint<0.5) angle=0.0;
    float pivot=aJoint<2.5?-0.03:0.23;
    float c=cos(angle),s=sin(angle),ratio=0.52/1.91;
    float y=p.y-pivot,z=p.z*ratio;
    p.y=c*y-s*z+pivot; p.z=(s*y+c*z)/ratio;
    n=vec3(n.x,c*n.y-s*n.z/ratio,ratio*s*n.y+c*n.z);
}
void main() {
    vec3 p=aPosition,n=aNormal;
    animate(p,n);
    vec4 world=aModel*vec4(p,1.0);
    mat3 m=mat3(aModel);
    vec3 scaleSquared=vec3(dot(m[0],m[0]),dot(m[1],m[1]),dot(m[2],m[2]));
    vNormal=normalize(m*(n/scaleSquared));
    vPosition=world.xyz; vUv=aUv; vTint=aTint*aColor; vPalette=aTint;
    vLocalY=aPosition.y+0.5;
    vShadow=uLightProjection*world; gl_Position=uViewProjection*world;
}
