// Pulse: makes collectables (gems, hearts, the goal flag) glow so they stand out.
// The brightness goes up and down over time, and a bright band sweeps across the sprite.
uniform sampler2D texture;  // the sprite sheet (set by ShaderManager)
uniform float time;         // seconds (set by SpriteSystem every frame)

void main()
{
    vec4 pixel = texture2D(texture, gl_TexCoord[0].xy);
    float pulse = 0.15 + 0.15 * sin(time * 4.0);
    // a diagonal shine that moves across the screen
    float band = sin((gl_FragCoord.x + gl_FragCoord.y) * 0.05 - time * 6.0);
    float shine = smoothstep(0.92, 1.0, band) * 0.5;
    vec3 color = pixel.rgb + vec3(pulse + shine);
    gl_FragColor = gl_Color * vec4(min(color, vec3(1.0)), pixel.a);
}
