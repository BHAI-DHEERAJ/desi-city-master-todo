#version 300 es
precision highp float;
layout(location=0) in vec3 aPosition;
layout(location=3) in mat4 aModel;
layout(location=9) in vec2 aMotion;
layout(location=10) in float aJoint;
uniform mat4 uLightProjection;
void main() {
    float angle=aJoint<0.5?0.0:((aJoint<1.5 || aJoint>3.5)?1.0:-1.0)*sin(aMotion.x)*0.45*aMotion.y;
    float pivot=aJoint<2.5?-0.03:0.23;
    float ratio=0.52/1.91;
    float c=cos(angle),s=sin(angle),y=aPosition.y-pivot,z=aPosition.z*ratio;
    vec3 p=vec3(aPosition.x,c*y-s*z+pivot,(s*y+c*z)/ratio);
    gl_Position=uLightProjection*aModel*vec4(p,1.0);
}
