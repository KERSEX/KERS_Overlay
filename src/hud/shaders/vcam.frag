#version 440
layout(location = 0) in vec3 v_color;
layout(location = 1) in vec3 v_normal;
layout(location = 2) in vec3 v_welt;
layout(location = 3) in vec4 v_muster;
layout(location = 4) in vec3 v_vorn;
layout(location = 5) in vec3 v_hinten;
layout(location = 6) in vec4 v_akzent;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 viewProj;
    vec4 lightDir;
    vec4 light;
    vec4 auge;
};

// Weiche Kante, ein Bildpunkt breit: MSAA glaettet nur die Raender der Dreiecke.
float kante(float d)
{
    float w = fwidth(d) * 0.7 + 1e-5;
    return smoothstep(-w, w, d);
}

void main()
{
    vec3 farbe = v_color;
    if (v_muster.z > 0.5) {
        vec3 lack = mix(v_hinten, v_vorn, kante(v_muster.x));
        lack = mix(v_akzent.rgb, lack, kante(abs(v_muster.x) - v_akzent.a));
        farbe *= mix(lack, v_akzent.rgb, kante(v_muster.y));
    }
    vec3 n = normalize(v_normal);
    vec3 zurSonne = normalize(-lightDir.xyz);
    vec3 blick = normalize(v_welt - auge.xyz);
    float sonne = light.y * max(dot(n, zurSonne), 0.0);
    if (v_muster.w > 0.0)       // Auto: Aufheller aus Blickrichtung, sonst ist die Schattenseite grau wie der Asphalt
        sonne = max(sonne, 0.45 * dot(n, -blick));
    // Von oben kommt mehr Umgebungslicht als vom Boden; eine ebene Strecke (n.y = 1) bekommt alles.
    vec3 bild = farbe * (light.x * mix(0.45, 1.0, n.y * 0.5 + 0.5) + sonne);
    if (v_muster.w > 0.0) {
        vec3 r = reflect(blick, n);
        float rand = pow(1.0 - max(dot(n, -blick), 0.0), 5.0);
        vec3 himmel = mix(vec3(0.10, 0.11, 0.13), vec3(0.80, 0.87, 1.0), smoothstep(-0.1, 0.7, r.y));
        bild += v_muster.w * (himmel * (0.07 + 0.6 * rand) + 0.55 * pow(max(dot(r, zurSonne), 0.0), 50.0));
    }
    fragColor = vec4(bild, 1.0);
}
