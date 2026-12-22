#version 440
// VirtualCam: Ecke = Position, Normale, Farbe. Farbe.a = Stoff: ganze Zahl = Art (0 eigene
// Farbe, 1 Lack, 2 Akzent, 3 Fluegel, 4 Reifenring, 5 Heckklappe), der Rest = halber Glanz.
// Instanz = Modellmatrix (vier Spalten) + Lackierung (VcLack) + Reifenfarbe.
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec4 color;
layout(location = 3) in vec4 m0;
layout(location = 4) in vec4 m1;
layout(location = 5) in vec4 m2;
layout(location = 6) in vec4 m3;
layout(location = 7) in vec4 vorn;
layout(location = 8) in vec4 hinten;
layout(location = 9) in vec4 akzent;
layout(location = 10) in vec4 fluegel;
layout(location = 11) in vec4 ebene;
layout(location = 12) in vec4 reifen;

layout(location = 0) out vec3 v_color;
layout(location = 1) out vec3 v_normal;
layout(location = 2) out vec3 v_welt;
layout(location = 3) out vec4 v_muster;     // Abstand zur Trennlinie, zur Nasenspitze, Lack ja/nein, Glanz
layout(location = 4) out vec3 v_vorn;
layout(location = 5) out vec3 v_hinten;
layout(location = 6) out vec4 v_akzent;     // a = halbe Breite des Zierstreifens

layout(std140, binding = 0) uniform buf {
    mat4 viewProj;
    vec4 lightDir;
    vec4 light;     // x = Umgebung, y = Diffus
    vec4 auge;
};

void main()
{
    mat4 model = mat4(m0, m1, m2, m3);
    vec3 p = position, n = normal;
    vec2 ab = p.yz - vec2(0.355, 1.70);
    if (abs(p.x) > 0.66 && dot(ab, ab) < 0.13) {        // Vorderraeder einschlagen (akzent.a, Strecke: 0)
        float c = cos(akzent.a), s = sin(akzent.a), nabe = 0.81 * sign(p.x);
        mat3 dreh = mat3(c, 0.0, -s, 0.0, 1.0, 0.0, s, 0.0, c);
        p = dreh * (p - vec3(nabe, 0.0, 1.70)) + vec3(nabe, 0.0, 1.70);
        n = dreh * n;
    }
    vec4 welt = model * vec4(p, 1.0);
    int art = int(color.a);
    v_color = color.rgb * (art == 2 ? akzent.rgb : art == 3 ? fluegel.rgb : art == 4 ? reifen.rgb
                           : art == 5 ? mix(fluegel.rgb, akzent.rgb, fluegel.a) : vec3(1.0));
    v_normal = mat3(model) * n;
    v_welt = welt.xyz;
    v_muster = vec4(dot(ebene, vec4(position, 1.0)), position.z - hinten.a, art == 1 ? 1.0 : 0.0, fract(color.a) * 2.0);
    v_vorn = vorn.rgb;
    v_hinten = hinten.rgb;
    v_akzent = vec4(akzent.rgb, vorn.a);
    gl_Position = viewProj * welt;
}
