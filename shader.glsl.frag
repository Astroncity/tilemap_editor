#version 330

in vec2 fragTexCoord;
out vec4 finalColor;

uniform sampler2D baseTexture;
uniform vec2 u_resolution;

struct Light {
    float str;
    vec2 pos;
    vec3 color;
};

uniform Light lights[2];
vec3 ambient = vec3(0.1, 0.1, 0.1);

vec3 brightness(vec2 pixel, Light light) {
    float falloff = 8.0 * (1.0 / light.str);
    float dist = dot(pixel - light.pos, pixel - light.pos);
    float intensity = light.str * pow(0.1, dist * falloff);
    return light.color * intensity;
}

void main() {
    vec2 pixel = fragTexCoord;

    vec3 lightColor = vec3(0.0);
    for (int i = 0; i < 2; i++) {
        lightColor += brightness(pixel, lights[i]);
    }

    vec4 sceneColor = texture(baseTexture, fragTexCoord);

    vec3 finalLighting = clamp(ambient + lightColor, 0.0, 1.0);
    finalColor = vec4(sceneColor.rgb * finalLighting, sceneColor.a);
}
