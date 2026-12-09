// Flash: used on the player for a short time after getting hurt. The sprite blinks between
// white and see-through, which shows the player can't be hurt again yet.
uniform sampler2D texture;  // the sprite sheet (set by ShaderManager)
uniform float time;         // seconds (set by SpriteSystem every frame)

void main()
{
    vec4 pixel = texture2D(texture, gl_TexCoord[0].xy);
    float blink = step(0.0, sin(time * 40.0));       // 0 or 1, about 6 times a second
    vec3 color = mix(pixel.rgb, vec3(1.0), 0.7 * blink);
    float alpha = pixel.a * mix(0.35, 1.0, blink);
    gl_FragColor = gl_Color * vec4(color, alpha);
}
