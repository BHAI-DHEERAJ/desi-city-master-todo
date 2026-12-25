#version 300 es
precision highp float;
in vec3 vPosition;
in vec3 vNormal;
in vec2 vUv;
in vec3 vTint;
in vec3 vPalette;
in float vLocalY;
in vec4 vShadow;
uniform sampler2D uTexture;
uniform sampler2D uShadow;
uniform sampler2D uNormal;
uniform sampler2D uSurfaceMap;
uniform vec3 uEye;
uniform vec3 uLamp;
uniform vec3 uSun;
uniform vec3 uHorizon;
uniform float uDaylight;
uniform float uWet;
uniform float uWorldUvScale;
uniform float uRoughness;
uniform float uEmission;
uniform float uCrowd;
uniform float uPaint;
out vec4 fragColor;
float visibility(vec3 normal,vec3 light) {
    vec3 p=vShadow.xyz/vShadow.w*0.5+0.5;
    if(p.z>1.0 || p.z<0.0 || any(lessThan(p.xy,vec2(0.0))) || any(greaterThan(p.xy,vec2(1.0)))) return 1.0;
    float bias=max(0.0015*(1.0-dot(normal,light)),0.00035);
    vec2 texel=1.0/vec2(textureSize(uShadow,0));
    float sum=0.0;
    for(int x=-1;x<=1;x+=2) for(int y=-1;y<=1;y+=2)
        sum+=p.z-bias<=texture(uShadow,p.xy+vec2(float(x),float(y))*texel*0.7).r ? 1.0 : 0.0;
    return sum*0.25;
}
void main() {
    vec3 n=normalize(vNormal);
    if(uCrowd>0.5) {
        vec3 q1=dFdx(vPosition), q2=dFdy(vPosition);
        vec2 st1=dFdx(vUv), st2=dFdy(vUv);
        float det=st1.x*st2.y-st1.y*st2.x;
        if(abs(det)>0.00000001) {
            vec3 t=normalize((q1*st2.y-q2*st1.y)*sign(det));
            vec3 b=normalize((-q1*st2.x+q2*st1.x)*sign(det));
            vec3 bump=texture(uNormal,vUv).xyz*2.0-1.0;
            bump.xy*=0.45;
            n=normalize(t*bump.x+b*bump.y+n*bump.z);
        }
    }
    vec3 sun=normalize(uSun);
    float diffuse=max(dot(n,sun),0.0);
    vec3 delta=uLamp-vPosition;
    float distanceToLamp=length(delta);
    float local=max(dot(n,normalize(delta)),0.0)*max(1.0-distanceToLamp/8.0,0.0);
    float shadow=visibility(n,sun);
    vec3 lighting=mix(vec3(0.075,0.10,0.19),vec3(0.38,0.43,0.49),uDaylight)
        +vec3(0.78,0.72,0.60)*diffuse*shadow*uDaylight
        +vec3(1.0,0.70,0.35)*local*mix(1.4,0.65,uDaylight);
    vec2 uv=vUv;
    if(uWorldUvScale>0.0) {
        vec3 a=abs(n);
        uv=(a.y>=a.x && a.y>=a.z)?vPosition.xz:((a.x>=a.z)?vPosition.zy:vPosition.xy);
        uv*=uWorldUvScale;
    }
    vec3 base=texture(uTexture,uv).rgb;
    if(uCrowd>0.5) {
        float skin=smoothstep(0.015,0.09,base.r-base.g) *
                   smoothstep(0.005,0.07,base.g-base.b);
        float cloth=smoothstep(0.10,0.18,vLocalY)*(1.0-smoothstep(0.69,0.79,vLocalY))*(1.0-skin);
        float changed=step(0.02,length(vPalette-vec3(1.0)));
        float luminance=dot(base,vec3(0.299,0.587,0.114));
        base=mix(base,luminance*vPalette*1.30,cloth*changed*0.78);
    } else if(uPaint>0.5) {
        vec3 original=base*vTint/max(vPalette,vec3(0.001));
        float luma=dot(original,vec3(0.299,0.587,0.114));
        float changed=step(0.02,length(vPalette-vec3(1.0)));
        float paint=smoothstep(0.08,0.32,luma)*changed;
        base=mix(original,luma*vPalette*1.40,paint*0.86);
    } else base*=vTint;
    vec3 axis=abs(n);
    vec2 surfaceUv=(axis.y>=axis.x && axis.y>=axis.z)?vPosition.xz:
                   ((axis.x>=axis.z)?vPosition.zy:vPosition.xy);
    float grain=texture(uSurfaceMap,surfaceUv*1.7).r;
    base*=mix(0.91,1.09,grain);
    vec3 color=base*lighting;
    color=mix(color,vTint,uEmission);
    vec3 view=normalize(uEye-vPosition);
    vec3 halfway=normalize(sun+view);
    float rough=max(0.12,uRoughness-uWet*0.22);
    float specular=pow(max(dot(n,halfway),0.0),mix(96.0,6.0,rough));
    color+=vec3(1.0,0.88,0.71)*specular*(1.0-rough)*0.32*shadow*uDaylight;
    float fog=clamp((length(uEye-vPosition)-45.0)/90.0,0.0,0.82);
    fragColor=vec4(mix(color,uHorizon,fog),1.0);
}
