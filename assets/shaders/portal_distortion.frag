uniform sampler2D texture;
uniform float time;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec2 centered = uv - vec2(0.5, 0.5);
    float angle = atan(centered.y, centered.x);
    float radius = length(centered);
    float wave = 0.025 * sin(angle * 7.0 + time * 3.0);
    float ringRadius = 0.31 + wave;
    float ring = 1.0 - smoothstep(0.025, 0.075, abs(radius - ringRadius));
    float core = 1.0 - smoothstep(0.03, 0.30, radius);
    vec3 color = mix(vec3(0.18, 0.55, 1.0), vec3(0.78, 0.24, 1.0),
                     0.5 + 0.5 * sin(angle * 2.0 + time * 2.0));
    float alpha = max(ring, core * 0.18);
    gl_FragColor = vec4(color * gl_Color.rgb,
                        alpha * gl_Color.a * (0.78 + 0.22 * sin(time * 5.0)));
}
