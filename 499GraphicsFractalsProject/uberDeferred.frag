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

layout (location = 0) in vec3 in_Position;
layout (location = 1) in vec3 in_Normal;
uniform Material material;
uniform Light light;
uniform vec3 viewPosition;
#if defined (PLANT) || defined(LEAF)
layout (location = 2) in vec3 in_Color;
#elif defined(DEFAULT)
layout (location = 2) in vec2 in_TexCoord0;
layout (location = 3) in vec3 in_Color;
uniform sampler2D diffuseMap;
uniform sampler2D specularMap;
#endif

layout (location = 0) out vec4 out_Color;
layout (location = 1) out vec4 g_Position;
layout (location = 2) out vec4 g_Normal;
layout (location = 3) out vec4 g_Diffuse;
layout (location = 4) out vec3 g_Ambient;
layout (location = 5) out vec3 g_Specular;

layout (binding = 5) uniform sampler2D PositionTex;
layout (binding = 6) uniform sampler2D NormalTex;
layout (binding = 7) uniform sampler2D DiffuseTex;
layout (binding = 8) uniform sampler2D AmbientTex;
layout (binding = 9) uniform sampler2D SpecularTex;


uniform uint pass;

// for shadows =====================================================================


#ifdef SHADOW
uniform mat4 ShadowMatrix;
uniform sampler2DShadow ShadowMap;
uniform uint shadowType;
uniform vec3 offsetTexSize;
uniform sampler3D offsetTex;
uniform float radius;
#endif

float getShadow(vec3 pos)
{
	float shadow = 1.0;

#ifdef SHADOW
	vec4 ShadowCoord = ShadowMatrix * vec4(pos, 1.0);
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


// =================================================================================
//									Passes
// =================================================================================

void pass0() // depth?
{
	
}

void pass1() // g-buffer
{
	g_Position = vec4(in_Position, 1.0);
	vec3 N = gl_FrontFacing ? normalize(in_Normal) : -normalize(in_Normal);
	

#if defined(LEAF)
	g_Normal = vec4(-N, material.shininess); // a = shininess
	g_Diffuse = vec4(material.diffuse, 1.0);
	g_Ambient = material.ambient;
	g_Specular = vec3(0);

#else 
  #if defined(PLANT)

	vec3 c = in_Color;
	vec3 specular = material.specular;

  #elif defined(DEFAULT)
	
	vec3 texColor = texture(diffuseMap, in_TexCoord0).rgb;
	vec3 c = blendSoftLight(in_Color.rgb, texColor);
	
	if (length(c) ==0)
	{
		c = texColor;
	}

	vec3 specular = material.specular * vec3(texture(specularMap, in_TexCoord0));

  #endif
	g_Normal = vec4(N, material.shininess); // a = shininess
	g_diffuse = vec4(material.diffuse * c, 0.0);
	g_Ambient = material.ambient * c;
	g_Specular = specular;

#endif
	
}

void pass2() // lighting
{

	vec2 uv = gl_FragCoord.xy/ vec2(textureSize(NormalTex, 0));
	vec4 normalData = texture(NormalTex, uv);
	vec4 diffuseData = texture(DiffuseTex, uv);
	
	vec3 position = vec3(texture(PositionTex, uv));
	
	vec3 normal = normalData.xyz;
	vec3 diffuse = diffuseData.rgb;
	vec3 ambient = vec3(texture(AmbientTex, uv)); 
	vec3 specular = vec3(texture(SpecularTex, uv));
	
	float shininess = normalData.w;
	bool isLeaf = diffuseData.a > 0.5;

	if (dot(normalData.xyz, normalData.xyz) < 0.5) discard; // don't need to render if it's background

	vec3 N = normal;
    vec3 L = normalize(light.position);
    vec3 E = normalize(viewPosition - position);
    vec3 H = normalize(L + E);

    float Kd = max(dot(L, N), 0.0);
    float Ks = Kd > 0.0 ? pow(max(dot(N, H), 0.0), shininess) : 0.0;

	vec3 amb = ambient * light.ambient;
    vec3 diff  = light.diffuse * diffuse * Kd * 2.0;
    vec3 spec = Ks * light.specular * specular;
    
	float shadow = isLeaf ? 1.0 : getShadow(position);

	out_Color = vec4(amb + ((diff+spec)*shadow) , 1.0);
}

// =================================================================================

void main() 
{
	if (pass == 0) pass0();
	else if (pass == 1) pass1();
	else if (pass == 2) pass2();
}
