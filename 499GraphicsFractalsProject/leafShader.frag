#version 430 core
#define LEAF
struct Material 
{
	vec3 ambient;
	vec3 diffuse;
	vec3 specular;
	float shininess;
};

struct Light 
{
	vec3 position;
	vec3 ambient;
	vec3 diffuse;
	vec3 specular;
};

#ifdef PLANT
layout (location = 0) in vec3 in_Position;
layout (location = 1) in vec3 in_Normal;
layout (location = 2) in vec3 in_Color;
layout (location = 0) out vec4 out_Color;
uniform vec3 viewPosition;
uniform Light light;
uniform Material material;
#endif

#ifdef LEAF
layout (location = 0) in vec3 in_Position;
layout (location = 1) in vec3 in_Normal;
layout (location = 2) in vec3 in_Color;
layout (location = 0) out vec4 out_Color;
uniform vec3 viewPosition;
uniform Light light;
uniform Material material;
#endif

#ifdef DEFAULT
layout (location = 0) in vec3 in_Position;
layout (location = 1) in vec3 in_Normal;
layout (location = 2) in vec2 in_TexCoord0;
layout (location = 3) in vec3 in_Color;
layout (location = 0) out vec4 out_Color;
uniform sampler2D diffuseMap;
uniform sampler2D specularMap;
in vec4 ShadowCoord;
uniform sampler2DShadow ShadowMap;
uniform vec3 viewPosition;
uniform Light light;
uniform Material material;
#endif

vec3 overlay(vec3 base, vec3 blend)
{
    vec3 multiply = 2.0 * base * blend;
    vec3 screen   = 1.0 - 2.0 * (1.0 - base) * (1.0 - blend);
    return mix(multiply, screen, step(0.5, base));
}

float getShadow()
{
	float shadow = 1.0;
#ifdef DEFAULT
    shadow = textureProj(ShadowMap, ShadowCoord);
    float sum =  0;
	sum += textureProjOffset(ShadowMap, ShadowCoord, ivec2(-1, -1));
    sum += textureProjOffset(ShadowMap, ShadowCoord, ivec2(-1, 1));
    sum += textureProjOffset(ShadowMap, ShadowCoord, ivec2(1, 1));
    sum += textureProjOffset(ShadowMap, ShadowCoord, ivec2(1, -1));
	return sum / 4;
#endif
	return shadow;
}


float softLightComponent(float base, float detail) 
{
    if (detail <= 0.5) 
	{
        return base - (1.0 - 2.0 * detail) * base * (1.0 - base);
    } 
	else 
	{
        return base + (2.0 * detail - 1.0) * (sqrt(base) - base);
    }
}

vec3 blendSoftLight(vec3 baseColor, vec3 detailColor) 
{
    return vec3(
        softLightComponent(baseColor.r, detailColor.r),
        softLightComponent(baseColor.g, detailColor.g),
        softLightComponent(baseColor.b, detailColor.b)
    );
}

vec3 getDiffSpec(vec3 c, vec3 N)
{
    vec3 L = normalize(light.position);
    vec3 E = normalize(viewPosition - in_Position);
    vec3 H = normalize(L + E);

    float Kd = max(dot(L, N), 0.0);
    float Ks = Kd > 0.0 ? pow(max(dot(N, H), 0.0), material.shininess) : 0.0;

    vec3 diffuse  = light.diffuse * material.diffuse * c * Kd * 2.0;
    vec3 specular = Ks * light.specular * material.specular;
    return diffuse + specular;
}


vec3 blinnPhongDiffSpec(vec3 c, vec3 N)
{
#if defined(DEFAULT)
	vec3 L = normalize(light.position);
	vec3 E = normalize(viewPosition - in_Position);
	vec3 H = normalize(L + E);
	float Kd = max(dot(L, N), 0.0);
	float Ks = Kd > 0 ? pow(max(dot(N, H), 0.0), material.shininess) : 0.0;
	vec3 specular = Ks * light.specular * material.specular * vec3(texture(specularMap, in_TexCoord0));
	vec3 diffuse = light.diffuse * material.diffuse * c * Kd *2 ;
	c = diffuse + specular;
	//out_Color = vec4((ambient + getShadow()*(diffuse + specular)), 1.0);
#endif
	return c;
}



void main() 
{
	vec3 N = gl_FrontFacing ? normalize(in_Normal) : -normalize(in_Normal);
#ifdef PLANT
	vec3 L = normalize(light.position);
	vec3 E = normalize(viewPosition - in_Position);
	vec3 H = normalize(L + E);
	float Kd = max(dot(L, N), 0.0);
	float Ks = Kd > 0 ? pow(max(dot(N, H), 0.0), material.shininess) : 0.0;
	vec3 c = in_Color.rgb;
	vec3 ambient = material.ambient * light.ambient * c;
	vec3 difSpec = getDiffSpec(c, N);
	out_Color = vec4((ambient + diffuse + specular), 1.0);
#endif

#ifdef LEAF
	vec3 L = normalize(light.position);
	vec3 E = normalize(viewPosition - in_Position);
	vec3 H = normalize(L + E);
	float Kd = max(dot(L, N), 0.0);
	float Ks = Kd > 0 ? pow(max(dot(N, H), 0.0), material.shininess) : 0.0;
	vec3 ambient = material.ambient * light.ambient;
	vec3 specular = Ks * light.specular * material.specular;
	vec3 diffuse = light.diffuse * material.diffuse * Kd * 2;
	out_Color = vec4((ambient + diffuse + specular), 1.0);
#endif

#ifdef DEFAULT
	vec3 texColor = texture(diffuseMap, in_TexCoord0).rgb;
	vec3 c = blendSoftLight(in_Color.rgb, texColor);
	if (length(c) ==0)
	{
		c = texColor;
	}
	vec3 ambient = material.ambient * light.ambient * c;

	vec3 difSpec = blinnPhongDiffSpec(c, N);

	out_Color = vec4((ambient + getShadow()*difSpec), 1.0);
#endif

}
