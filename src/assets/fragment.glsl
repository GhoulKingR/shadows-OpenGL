#version 330 core

in vec3 NORMAL;
in vec4 SHADOW_POS;

uniform vec3 aColor;
uniform vec3 directionalLight;
uniform vec3 lightColor;
uniform vec3 viewPos;

out vec4 FragColor;

uniform sampler2D depthMap;

float calculate_shadow(float NdotL) {
    vec4 coord = (SHADOW_POS + 1.0) * 0.5;
    float depth = coord.z;
    float desired = texture(depthMap, coord.xy).r;
    float bias = 0.001;

    if (depth - bias <= desired) {
        return 1.0;
    } else {
        return 0.0;
    }
}

void main() {
    float ambientStrength = 0.3;
    float specularStrength = 0.5;
    vec3 ambient = lightColor * ambientStrength;
    vec3 albedo = ambient;

    // diffuse light
    float NdotL = dot(NORMAL, directionalLight);
    if (NdotL > 0) {
        float shadow = calculate_shadow(NdotL);
        albedo += shadow * NdotL;

        vec3 reflected = reflect(-directionalLight, NORMAL);
        float spec = pow(dot(reflected, normalize(viewPos)), 32.0);
        albedo += shadow * specularStrength * spec * lightColor;
    }

    FragColor = vec4(albedo * aColor, 1.0);
}
