#version 300 es
precision highp float;
in vec2 vNdc;
uniform vec3 uForward;
uniform vec3 uRight;
uniform vec3 uUp;
uniform float uAspect;
out vec4 fragColor;
void main() {
    vec3 ray=normalize(uForward+0.57735*(uRight*vNdc.x*uAspect+uUp*vNdc.y));
    float elevation=clamp(ray.y*1.5,0.0,1.0);
    vec3 color=mix(vec3(0.66,0.77,0.83),vec3(0.19,0.45,0.72),pow(elevation,0.65));
    float sun=clamp(dot(ray,normalize(vec3(0.45,0.85,0.30))),0.0,1.0);
    color+=vec3(1.0,0.78,0.47)*(0.16*pow(sun,32.0)+0.75*smoothstep(0.9995,0.9998,sun));
    fragColor=vec4(color,1.0);
}
