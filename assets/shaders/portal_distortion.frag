uniform sampler2D texture;
uniform float time;
uniform vec4 atlasRegion;

void main() {
    vec2 uv = (gl_TexCoord[0].xy - atlasRegion.xy) / atlasRegion.zw;
    vec2 centered = uv - vec2(0.5, 0.5);
    float angle = atan(centered.y, centered.x);
    float radius = length(centered);
    vec2 distortion = centered * (0.012 * sin(angle * 6.0 + time * 3.0));
    distortion += vec2(0.004 * sin(time * 4.0 + uv.y * 18.0), 0.0);
    vec2 sampleUv = atlasRegion.xy + clamp(uv + distortion, 0.0, 1.0) * atlasRegion.zw;
    vec4 texel = texture2D(texture, sampleUv) * gl_Color;
    float pulse = 0.76 + 0.24 * sin(time * 5.0);
    float ringRadius = 0.31 + 0.018 * sin(angle * 7.0 + time * 3.0);
    float ring = 1.0 - smoothstep(0.025, 0.075, abs(radius - ringRadius));
    vec3 red = mix(vec3(0.48, 0.025, 0.09), vec3(1.0, 0.20, 0.34),
                   0.5 + 0.5 * sin(angle * 2.0 + time * 2.0));
    vec3 color = mix(texel.rgb, red, 0.30 + 0.35 * ring);
    gl_FragColor = vec4(color * pulse, texel.a * pulse);
}
