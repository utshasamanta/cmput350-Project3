uniform sampler2D texture;
uniform float time;

void main() {
    vec4 texel = texture2D(texture, gl_TexCoord[0].xy) * gl_Color;
    float pulse = 0.72 + 0.28 * sin(time * 8.0);
    vec3 glow = mix(vec3(0.20, 0.55, 1.0), vec3(0.72, 0.30, 1.0),
                    0.5 + 0.5 * sin(time * 5.0));
    gl_FragColor = vec4(mix(texel.rgb, glow, 0.58) * pulse, texel.a);
}
