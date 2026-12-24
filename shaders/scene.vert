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
uniform mat4 uViewProjection;
uniform mat4 uLightProjection;
out vec3 vPosition;
out vec3 vNormal;
out vec2 vUv;
out vec3 vTint;
out vec4 vShadow;
float jointAngle() {
    if(aJoint<0.5) return 0.0;
    float signAngle=(aJoint<1.5 || aJoint>3.5)?1.0:-1.0;
    return signAngle*sin(aMotion.x)*0.45*aMotion.y;
}
void main() {
    float angle=jointAngle();
    float pivot=aJoint<2.5?-0.03:0.23;
    float c=cos(angle),s=sin(angle),ratio=0.52/1.91;
    vec3 position=aPosition;
    float y=position.y-pivot,z=position.z*ratio;
    position.y=c*y-s*z+pivot;
    position.z=(s*y+c*z)/ratio;
    vec3 normal=vec3(aNormal.x,c*aNormal.y-s*aNormal.z/ratio,
                     ratio*s*aNormal.y+c*aNormal.z);
    vec4 world=aModel*vec4(position,1.0);
    mat3 m=mat3(aModel);
    vec3 scaleSquared=vec3(dot(m[0],m[0]),dot(m[1],m[1]),dot(m[2],m[2]));
    vNormal=normalize(m*(normal/scaleSquared));
    vPosition=world.xyz;
    vUv=aUv;
    vTint=aTint*aColor;
    vShadow=uLightProjection*world;
    gl_Position=uViewProjection*world;
}
