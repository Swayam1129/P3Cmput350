// Water / lava: moving light ripples on top of the tile, so liquids look alive.
// The ripples use the screen position (gl_FragCoord), so neighbouring tiles line up
// and the pattern flows across the whole pool instead of repeating per tile.
uniform sampler2D texture;  // the sprite sheet (set by ShaderManager)
uniform float time;         // seconds (set by SpriteSystem every frame)

void main()
{
    vec4 pixel = texture2D(texture, gl_TexCoord[0].xy);
    vec2 p = gl_FragCoord.xy;
    float wave = sin(p.x * 0.045 + time * 2.0) + sin(p.y * 0.09 - time * 3.0)
               + sin((p.x + p.y) * 0.03 + time * 1.3);
    float light = 0.08 * wave;                       // -0.24 .. 0.24
    float caustic = smoothstep(2.2, 2.9, wave) * 0.3; // bright spots where the waves meet
    vec3 color = pixel.rgb * (1.0 + light) + vec3(caustic);
    gl_FragColor = gl_Color * vec4(min(color, vec3(1.0)), pixel.a * 0.9);
}
