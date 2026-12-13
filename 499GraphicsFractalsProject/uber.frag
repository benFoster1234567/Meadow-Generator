#version 430 core




#define SHADOW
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

#elif defined(LEAF)
layout (location = 0) in vec3 in_Position;
layout (location = 1) in vec3 in_Normal;
layout (location = 2) in vec3 in_Color;
layout (location = 0) out vec4 out_Color;
uniform vec3 viewPosition;
uniform Light light;
uniform Material material;

#elif defined(DEFAULT)
layout (location = 0) in vec3 in_Position;
layout (location = 1) in vec3 in_Normal;
layout (location = 2) in vec2 in_TexCoord0;
layout (location = 3) in vec3 in_Color;
layout (location = 0) out vec4 out_Color;
uniform sampler2D diffuseMap;
uniform sampler2D specularMap;
uniform vec3 viewPosition;
uniform Light light;
uniform Material material;
#endif

// for shadows =====================================================================


#ifdef SHADOW
uniform mat4 ShadowMatrix;
//in vec4 ShadowCoord;
uniform sampler2DShadow ShadowMap;
uniform uint shadowType;
uniform uint depth;
uniform vec3 offsetTexSize;
uniform sampler3D offsetTex;
uniform float radius;
#endif

float getShadow()
{
	float shadow = 1.0;

#ifdef SHADOW
	vec4 ShadowCoord = ShadowMatrix * vec4(in_Position, 1.0);
    float sum =  0;
	switch(shadowType)
	{


	case 0: //basic


		shadow = textureProj(ShadowMap, ShadowCoord);
	break;


	case 1: //PCF

		int offset = 2;

		sum += textureProjOffset(ShadowMap, ShadowCoord, ivec2(-offset, -offset));
		sum += textureProjOffset(ShadowMap, ShadowCoord, ivec2(-offset,  offset));
		sum += textureProjOffset(ShadowMap, ShadowCoord, ivec2( offset,  offset));
		sum += textureProjOffset(ShadowMap, ShadowCoord, ivec2( offset, -offset));

		sum += textureProjOffset(ShadowMap, ShadowCoord, ivec2(0, -offset));
		sum += textureProjOffset(ShadowMap, ShadowCoord, ivec2(0,  offset));
		sum += textureProjOffset(ShadowMap, ShadowCoord, ivec2( -offset, 0));
		sum += textureProjOffset(ShadowMap, ShadowCoord, ivec2( offset, 0));

		shadow = sum / 8;	
		
		//if (shadow > 0.9999) shadow = 1;

	break;


	case 2: //randomSampling


		ivec3 offsetCoord;
		offsetCoord.xy = ivec2( mod( gl_FragCoord.xy, offsetTexSize.xy ) );
		int samplesDiv2 = int(offsetTexSize.z);
		vec4 sc = ShadowCoord;
		sum = 0;
		
		for (int i = 0; i < 4; ++i)
		{
			offsetCoord.z = i;
			vec4 offsets = texelFetch(offsetTex,offsetCoord,0) * radius * ShadowCoord.w;
			sc.xy = ShadowCoord.xy + offsets.xy;
			sum += textureProj(ShadowMap, sc);
			sc.xy = ShadowCoord.xy + offsets.zw;
			sum += textureProj(ShadowMap, sc);
		}
		
		shadow = sum / 8.0;
		
		if (shadow != 1.0 && shadow != 0.0)
		{
			for (int i = 4; i < samplesDiv2; i++)
			{
				offsetCoord.z = i;
				vec4 offsets = texelFetch(offsetTex, offsetCoord,0) *
				radius * ShadowCoord.w;
				sc.xy = ShadowCoord.xy + offsets.xy;
				sum+=textureProj(ShadowMap, sc);
				sc.xy = ShadowCoord.xy + offsets.zw;
				sum+=textureProj(ShadowMap, sc);
			}
			shadow = sum / float(samplesDiv2 * 2.0);
		}
	
	break;
	}
#endif
	return shadow;
}


// =================================================================================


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
	if (depth == 0)
	{
		vec3 N = gl_FrontFacing ? normalize(in_Normal) : -normalize(in_Normal);
#ifdef PLANT
		vec3 c = in_Color.rgb;
		vec3 ambient = material.ambient * light.ambient * c;
		vec3 difSpec = getDiffSpec(c, N);
		out_Color = vec4((ambient + getShadow() * difSpec), 1.0);
#elif defined(LEAF)
		vec3 L = normalize(light.position);
		vec3 E = normalize(viewPosition - in_Position);
		vec3 H = normalize(L + E);
		float Kd = max(dot(L, -N), 0.0);
		vec3 ambient = material.ambient * light.ambient;
		vec3 diffuse = light.diffuse * material.diffuse * Kd * 2;
		out_Color = vec4((ambient + diffuse), 1.0);
#elif defined(DEFAULT)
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
}
