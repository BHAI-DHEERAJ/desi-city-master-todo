#version 300 es
precision highp float;
in vec2 vNdc;
uniform vec3 uForward;
uniform vec3 uRight;
uniform vec3 uUp;
uniform float uAspect;
uniform vec3 uSun;
uniform vec3 uHorizon;
uniform float uDaylight;
uniform float uWet;
out vec4 fragColor;
void main() {
    vec3 ray=normalize(uForward+0.57735*(uRight*vNdc.x*uAspect+uUp*vNdc.y));
    float elevation=clamp(ray.y*1.5,0.0,1.0);
    vec3 zenith=mix(vec3(0.025,0.04,0.11),vec3(0.19,0.45,0.72),uDaylight);
    vec3 color=mix(uHorizon,zenith,pow(elevation,0.65));
    color=mix(color,uHorizon,uWet*0.38);
    float sun=clamp(dot(ray,normalize(uSun)),0.0,1.0);
    color+=vec3(1.0,0.78,0.47)*(0.16*pow(sun,32.0)+0.75*smoothstep(0.9995,0.9998,sun))*uDaylight*(1.0-uWet);
    fragColor=vec4(color,1.0);
}
