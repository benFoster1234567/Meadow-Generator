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
uniform mat4 projection;
uniform mat4 view;
uniform vec3 viewPosition;

uniform uint passCutoff = 0;
//uint passCutoff = 0;
bool showShadow = true;
bool showAo = true;

#if defined (PLANT) || defined(LEAF)
layout (location = 2) in vec3 in_Color;
#elif defined(DEFAULT)
layout (location = 2) in vec2 in_TexCoord0;
layout (location = 3) in vec3 in_Color;

layout (binding = 0) uniform sampler2D diffuseMap;
layout (binding = 1) uniform sampler2D specularMap;
#endif

layout (location = 0) out vec4 out_Color;
layout (location = 1) out vec4 g_Position;
layout (location = 2) out vec4 g_Normal;
layout (location = 3) out vec4 g_Diffuse;
layout (location = 4) out vec3 g_Ambient;
layout (location = 5) out vec3 g_Specular;
layout (location = 6) out float g_AoData;
layout (location = 7) out vec4 g_lit;

layout (binding = 5) uniform sampler2D PositionTex;
layout (binding = 6) uniform sampler2D NormalTex;
layout (binding = 7) uniform sampler2D DiffuseTex;
layout (binding = 8) uniform sampler2D AmbientTex;
layout (binding = 9) uniform sampler2D SpecularTex;
layout (binding = 10) uniform sampler2D AoTex;
layout (binding = 14) uniform sampler2D FxaaTex;

//AO
layout (binding = 11) uniform sampler2D RandTex;

const int kernelSize = 64;

uniform vec3 SampleKernel[kernelSize];
uniform float AORadius = 0.5;
uniform uint pass;

// for shadows =====================================================================


#ifdef SHADOW
uniform mat4 ShadowMatrix;
layout (binding = 12) uniform sampler2DShadow ShadowMap;
uniform uint shadowType;
uniform vec3 offsetTexSize;
layout (binding = 13) uniform sampler3D offsetTex;
uniform float radius;
#endif

float getLuma(vec3 rgb) {
    return dot(rgb, vec3(0.2126, 0.7152, 0.0722));
}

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
	return showShadow ? shadow : 1.0;
	//return 1.0;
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

void shadowPass() // depth?
{
	
}

void gBufferPass() // g-buffer
{
	g_Position = vec4(in_Position, 1.0);
	vec3 N = gl_FrontFacing ? normalize(in_Normal) : -normalize(in_Normal);
	g_Normal = vec4(N, material.shininess); // a = shininess
	

#if defined(LEAF)
	g_Diffuse = vec4(material.diffuse, 1.0);
	g_Ambient = material.ambient;
	g_Specular = vec3(0);

#else 
  #if defined(PLANT)
	vec3 c = in_Color;
	g_Diffuse = vec4(material.diffuse * c, 2.0);
	vec3 specular = material.specular;

  #elif defined(DEFAULT)
	vec3 texColor = texture(diffuseMap, in_TexCoord0).rgb;
	vec3 c = blendSoftLight(in_Color.rgb, texColor);
	
	if (length(c) ==0)
	{
		c = texColor;
	}

	vec3 specular = material.specular * vec3(texture(specularMap, in_TexCoord0));
	g_Diffuse = vec4(material.diffuse * c, 0.0);

  #endif
	
	g_Ambient = material.ambient * c;
	g_Specular = specular;

#endif
	
}

vec4 ambientOcclusionPass() // ambient occlusion
{
	vec2 uv = gl_FragCoord.xy/ vec2(textureSize(NormalTex, 0));
	vec2 randScale = vec2(textureSize(PositionTex, 0)) / 4.0;
	vec3 randDir = normalize(texture(RandTex, uv * randScale).xyz);
	
	vec3 n = normalize(mat3(view) * texture(NormalTex, uv).xyz);

	vec3 camPos = (view * vec4(texture(PositionTex, uv).xyz, 1.0)).xyz;
	bool isLeaf = texture(DiffuseTex, uv).a == 1.0;
	
	if (isLeaf && dot(n, camPos) > 0.0) n = -n;

	vec3 biTang = cross(n, randDir);

	if (length(biTang) < 0.001 )
	{
		biTang = cross( n , vec3(0,0,1));
	}

	biTang = normalize(biTang);
	vec3 tang = cross(biTang, n);
	mat3 toCamSpace = mat3(tang, biTang, n);

	float occlusionSum = 0.0;
	for (int i = 0; i < kernelSize; i++)//needs uniform?
	{
		vec3 samplePos = camPos + AORadius * (toCamSpace * SampleKernel[i]);
		
		vec4 p = projection * vec4(samplePos, 1.0);
		p*= 1.0/p.w;
		p.xyz = p.xyz * 0.5 + 0.5;

		vec3 sampleNormal = texture(NormalTex, p.xy).xyz;

		if (dot(sampleNormal, sampleNormal) < 0.5) continue;
		
		//corrected version:
		float surfaceZ = (view * vec4(texture(PositionTex, p.xy).xyz, 1.0)).z;
		float dz = surfaceZ - camPos.z;

		float bias = 0.02;

		float rangeCheck = smoothstep(
			0.0,
			1.0,
			AORadius / max(abs(camPos.z - surfaceZ), 0.0001)
		);

		if (surfaceZ > samplePos.z + bias )
		{
			occlusionSum += rangeCheck;
		}

		//gpu gems version:
		//float surfaceZ = (view * vec4(texture(PositionTex, p.xy).xyz, 1.0 )).z;
		//float dz = surfaceZ - camPos.z;
		//float bias = 0.0;
		//if( dz >= 0.0 && dz <= AORadius && surfaceZ > samplePos.z + bias) occlusionSum += 1.0;
	}
	float o = 1.0 - occlusionSum / kernelSize;
	g_AoData = o;
	return vec4(o,o,o,1);
}

vec4 blurPass()
{
	ivec2 pix = ivec2( gl_FragCoord.xy );
	float sum = 0.0;
	for( int x = -1; x <= 1; ++x ) 
	{
		for( int y = -1; y <= 1; y++ ) 
		{
			sum += texelFetchOffset( AoTex, pix, 0, ivec2(x,y) ).r;
		}
	}
	float ao = sum / 9.0;
	//ao = texelFetch(AoTex, pix, 0).r;
	g_AoData = ao;
	return vec4(ao, ao, ao, 1);
}

vec4 lightingPass() // lighting
{

	vec2 uv = gl_FragCoord.xy/ vec2(textureSize(NormalTex, 0));
	vec4 normalData = texture(NormalTex, uv);
	vec4 diffuseData = texture(DiffuseTex, uv);
	float aoVal = texture( AoTex, uv).r;
	aoVal = pow(aoVal, 2);
	aoVal = showAo ? aoVal : 1.0;
	vec3 position = vec3(texture(PositionTex, uv));
	bool isLeaf = diffuseData.a == 1.0;
	
	vec3 normal = normalData.xyz;
	normal *= isLeaf ? -1 : 1;

	vec3 diffuse = diffuseData.rgb;
	vec3 ambient = vec3(texture(AmbientTex, uv)); 
	vec3 specular = vec3(texture(SpecularTex, uv));
	
	float shininess = normalData.w;

	if (dot(normalData.xyz, normalData.xyz) < 0.5) discard; // don't need to render if it's background

	vec3 N = normal;
    vec3 L = normalize(light.position);
    vec3 E = normalize(viewPosition - position);
    vec3 H = normalize(L + E);

    float Kd = max(dot(L, N), 0.0);
    float Ks = Kd > 0.0 ? pow(max(dot(N, H), 0.0), shininess) : 0.0;
	//aoVal = diffuseData.a == 2.0? 1 : aoVal;

	vec3 amb = ambient * light.ambient * aoVal;
	//vec3 amb = ambient * light.ambient;
	//vec3 amb = light.ambient;
    vec3 diff  = light.diffuse * diffuse * clamp(1.25 * aoVal, 0.0,1.0) * Kd * 2.0;
    //vec3 diff  = light.diffuse * diffuse * Kd * 2.0;
    vec3 spec = Ks * light.specular * specular;
    
	float shadow = isLeaf ? 1.0 : getShadow(position);

	g_lit = vec4(amb + ((diff+spec)*shadow) , 1.0); 
	return g_lit;
}

float luma(vec3 color) {
    return dot(color, vec3(0.2126, 0.7152, 0.0722));
}

vec4 fxaaPass()
{
	vec2 invTexSize = 1.0 / vec2(textureSize(FxaaTex, 0));

	vec2 uv = gl_FragCoord.xy * invTexSize;

	vec4 NE = texture(FxaaTex, uv + vec2( 1, 1) * invTexSize);
	vec4 NW = texture(FxaaTex, uv + vec2(-1, 1) * invTexSize);
	vec4 SW = texture(FxaaTex, uv + vec2(-1,-1) * invTexSize);
	vec4 SE = texture(FxaaTex, uv + vec2( 1,-1) * invTexSize);

	float lNE = luma(NE.rgb);
	float lNW = luma(NW.rgb);
	float lSW = luma(SW.rgb);
	float lSE = luma(SE.rgb);

	vec4 C = texture(FxaaTex, uv);
	float lC = luma(C.rgb);

    float lMax = max(lC, max(max(lNE, lNW), max(lSW, lSE)));
    float lMin = min(lC, min(min(lNE, lNW), min(lSW, lSE)));

	float tau =  max(0.0312, lMax * 0.125);

	if (lMax - lMin > tau)
    {
        vec2 dir;
        dir.x = -((lNW + lNE) - (lSW + lSE));
        dir.y = (lNE + lSE) - (lNW + lSW);

        float FXAA_REDUCE_MUL = 1.0 / 8.0;
        float FXAA_REDUCE_MIN = 1.0 / 128.0;
        float FXAA_SPAN_MAX   = 8.0;

        float dirReduce = max((lNW + lNE + lSW + lSE) * (0.25 * FXAA_REDUCE_MUL), FXAA_REDUCE_MIN);
        float rcpDirMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);

        dir = clamp(dir * rcpDirMin, vec2(-FXAA_SPAN_MAX), vec2(FXAA_SPAN_MAX)) * invTexSize;

        vec3 rgbA = 0.5 * (
            texture(FxaaTex, uv + dir * (1.0 / 3.0 - 0.5)).rgb +
            texture(FxaaTex, uv + dir * (2.0 / 3.0 - 0.5)).rgb
        );

        vec3 rgbB = rgbA * 0.5 + 0.25 * (
            texture(FxaaTex, uv + dir * -0.5).rgb +
            texture(FxaaTex, uv + dir *  0.5).rgb
        );

        float lumaB = luma(rgbB);
        if ((lumaB < lMin) || (lumaB > lMax)) {
            return vec4(rgbA, C.a);
        } else {
            return vec4(rgbB, C.a);
        }
    }

	else
	{
		return C;
	}
}


// =================================================================================

void main() 
{
	if (pass == 0) shadowPass();
	else if (pass == 1) gBufferPass();
	else if (pass == 2) out_Color = ambientOcclusionPass();
	else if (pass == 3) out_Color = blurPass();
	else if (pass == 4) out_Color = lightingPass();
	else if (pass == 5) out_Color = fxaaPass();
}
