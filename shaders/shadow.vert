#version 300 es
precision highp float;
layout(location=0) in vec3 aPosition;
layout(location=3) in mat4 aModel;
layout(location=9) in vec2 aMotion;
layout(location=10) in float aJoint;
layout(location=11) in float aWeight;
layout(location=12) in vec2 aPose;
uniform mat4 uLightProjection;
void main() {
    float signAngle=(aJoint<1.5 || aJoint>3.5)?1.0:-1.0;
    float angle=signAngle*sin(aMotion.x)*(aPose.x==1.0?0.82:0.45)*aMotion.y*aWeight;
    if(aPose.x==2.0) angle=0.0;
    if(aPose.x==3.0) {
        float lift=sin(3.14159265*clamp(aPose.y/0.85,0.0,1.0));
        angle=(aJoint<2.5?0.28:0.65)*lift*aWeight;
    }
    if(aPose.x==4.0) angle=(aJoint<2.5?0.95:0.70)*aWeight;
    if(aJoint<0.5) angle=0.0;
    float pivot=aJoint<2.5?-0.03:0.23,ratio=0.52/1.91;
    float c=cos(angle),s=sin(angle),y=aPosition.y-pivot,z=aPosition.z*ratio;
    vec3 p=vec3(aPosition.x,c*y-s*z+pivot,(s*y+c*z)/ratio);
    gl_Position=uLightProjection*aModel*vec4(p,1.0);
}
