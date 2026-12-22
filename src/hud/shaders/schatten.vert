#version 440
// Schatten: das Auto noch einmal, laengs des Lichts auf seine Fahrbahn gedrueckt.
layout(location = 0) in vec3 position;
layout(location = 3) in vec4 m0;
layout(location = 4) in vec4 m1;
layout(location = 5) in vec4 m2;
layout(location = 6) in vec4 m3;

layout(std140, binding = 0) uniform buf {
    mat4 viewProj;
    vec4 lightDir;
    vec4 light;
    vec4 auge;
};

void main()
{
    mat4 model = mat4(m0, m1, m2, m3);
    vec3 licht = lightDir.xyz * mat3(model);       // im Auto-System (transponiert = zurueckgedreht)
    vec3 welt = (model * vec4(position - licht * (position.y / licht.y), 1.0)).xyz;
    gl_Position = viewProj * vec4(welt, 1.0);
    // Tiefe wie 1 m naeher an der Kamera: die Strecke liegt nie genau auf Radhoehe.
    vec4 nah = viewProj * vec4(mix(welt, auge.xyz, min(1.0 / distance(welt, auge.xyz), 0.5)), 1.0);
    gl_Position.z = nah.z / nah.w * gl_Position.w;
}
