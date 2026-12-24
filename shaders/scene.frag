#version 300 es
precision highp float;
in vec3 vPosition;
in vec3 vNormal;
in vec2 vUv;
in vec3 vTint;
in vec4 vShadow;
uniform sampler2D uTexture;
uniform sampler2D uShadow;
uniform vec3 uEye;
uniform vec3 uLamp;
uniform float uWorldUvScale;
uniform float uRoughness;
uniform float uEmission;
out vec4 fragColor;
float visibility(vec3 normal,vec3 light) {
    vec3 p=vShadow.xyz/vShadow.w*0.5+0.5;
    if(p.z>1.0 || p.z<0.0 || any(lessThan(p.xy,vec2(0.0))) || any(greaterThan(p.xy,vec2(1.0)))) return 1.0;
    float bias=max(0.0015*(1.0-dot(normal,light)),0.00035);
    vec2 texel=1.0/vec2(textureSize(uShadow,0));
    float sum=0.0;
    for(int x=-1;x<=1;++x) for(int y=-1;y<=1;++y)
        sum+=p.z-bias<=texture(uShadow,p.xy+vec2(float(x),float(y))*texel).r ? 1.0 : 0.0;
    return sum/9.0;
}
void main() {
    vec3 n=normalize(vNormal);
    vec3 sun=normalize(vec3(0.45,0.85,0.30));
    float diffuse=max(dot(n,sun),0.0);
    vec3 delta=uLamp-vPosition;
    float distanceToLamp=length(delta);
    float local=max(dot(n,normalize(delta)),0.0)*max(1.0-distanceToLamp/8.0,0.0);
    float shadow=visibility(n,sun);
    vec3 lighting=vec3(0.38,0.43,0.49)+vec3(0.78,0.72,0.60)*diffuse*shadow
        +vec3(1.0,0.70,0.35)*local*0.65;
    vec2 uv=vUv;
    if(uWorldUvScale>0.0) {
        vec3 a=abs(n);
        uv=(a.y>=a.x && a.y>=a.z)?vPosition.xz:((a.x>=a.z)?vPosition.zy:vPosition.xy);
        uv*=uWorldUvScale;
    }
    vec3 color=texture(uTexture,uv).rgb*vTint*lighting;
    color=mix(color,vTint,uEmission);
    vec3 view=normalize(uEye-vPosition);
    vec3 halfway=normalize(sun+view);
    float specular=pow(max(dot(n,halfway),0.0),mix(96.0,6.0,uRoughness));
    color+=vec3(1.0,0.88,0.71)*specular*(1.0-uRoughness)*0.32*shadow;
    float fog=clamp((length(uEye-vPosition)-45.0)/90.0,0.0,0.82);
    fragColor=vec4(mix(color,vec3(0.66,0.77,0.83),fog),1.0);
}
