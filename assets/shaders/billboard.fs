#version 330

in vec2 vUV;
in vec3 vWorldPos;
in vec4 vColor;

out vec4 finalColor;

uniform sampler2D texture0;
uniform sampler2D lightmap;

uniform vec4 gridBounds;
uniform float dynStrength;
uniform float ambientBoost;

void main()
{
    // Sample sprite and apply Raylib tint.
    vec4 base = texture(texture0, vUV) * vColor;

    // Alpha cutout.
    if (base.a < 0.1)
        discard;

    // Convert world position to lightmap UV.
    float u = (vWorldPos.x - gridBounds.x) * gridBounds.z;
    float v = (vWorldPos.z - gridBounds.y) * gridBounds.w;

    vec2 lmUV = clamp(vec2(u, v), 0.0, 1.0);

    // Sample existing dungeon lighting.
    vec3 dyn = texture(lightmap, lmUV).rgb;

    // Apply lighting.
    // Enhance weaker light contributions
    dyn = pow(max(dyn, vec3(0.0)), vec3(0.65));

    // Billboard-specific lighting adjustments
    float billboardAmbient = 0.2;
    float billboardStrength = 1.5;

    vec3 L = dyn * dynStrength * billboardStrength
        + vec3(ambientBoost + billboardAmbient);

    L = clamp(L, 0.0, 1.5);

    finalColor = vec4(base.rgb * L, base.a);
}