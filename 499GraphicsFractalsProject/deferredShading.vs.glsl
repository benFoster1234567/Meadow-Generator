#version 430 core


#define SHADOW
#if defined(PLANT) || defined(LEAF)
layout (location = 0) in vec3 in_Position;
layout (location = 1) in vec3 in_Normal;
layout (location = 2) in vec2 in_TexCoord0;
layout (location = 3) in mat4 in_InstanceData;

layout (location = 0) out vec3 out_Position;
layout (location = 1) out vec3 out_Normal;
layout (location = 2) out vec3 out_color;
uniform sampler2D noiseTexture;

#elif defined(DEFAULT)
layout (location = 0) in vec3 in_Position;
layout (location = 1) in vec3 in_Normal;
layout (location = 2) in vec2 in_TexCoord0;

layout (location = 0) out vec3 out_Position;
layout (location = 1) out vec3 out_Normal;
layout (location = 2) out vec2 out_TexCoord0;
layout (location = 3) out vec3 out_color;
uniform mat3 texture;
#endif



//universal
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

//for shadows
#ifdef SHADOW
out vec4 ShadowCoord;
uniform mat4 ShadowMatrix;
#endif



mat4 translate(vec3 delta) 
{
    return mat4(vec4(1.0, 0.0, 0.0, 0.0), vec4(0.0, 1.0, 0.0, 0.0), vec4(0.0, 0.0, 1.0, 0.0), vec4(delta, 1.0));
}

mat4 shearWithNoiseTexture(mat4 m)
{
#if defined(LEAF) || defined(PLANT)
	float u = m[3].x;
	float v = m[3].z;
	vec2 uvX = vec2(u * 0.01, v * 0.01);
	vec2 uvZ = vec2((u + 10)* 0.01, (v + 10)* 0.01);
	float noiseValueX = texture(noiseTexture, uvX).r;
	float noiseValueZ = texture(noiseTexture, uvZ).r;
	float shearX = (noiseValueX - 0.5) * .5;
	float shearZ = (noiseValueZ - 1) * .5;
	mat4 shearMat = mat4(
		1.0,0.0,0.0,0.0,
		shearX,1.0,shearZ,0.0,
		0.0,0.0f,1.0,0.0,
		0.0,0.0,0.0,1.0
	);
	vec3 t = vec3(m[3]);
	mat4 tMatrix = translate(t);
	m[3].x = 0;
	m[3].y = 0;
	m[3].z = 0;
	mat4 worldModel = tMatrix * shearMat * m;
	return worldModel;
#endif
	return m;
}


void main() 
{
#if defined(PLANT) || defined(LEAF)
	mat4 m = in_InstanceData;
	out_color = vec3(m[0].w, m[1].w, m[2].w);
	m[0].w = 0.0;
	m[1].w = 0.0;
	m[2].w = 0.0;
	m[3].w = 1.0;
	mat4 worldModel = shearWithNoiseTexture(m);
	vec3 worldPosition = vec3(worldModel * vec4(in_Position, 1.0));
	out_Position = worldPosition;
	out_Normal = mat3(transpose(inverse(worldModel))) * in_Normal;
	gl_Position = projection * view * vec4(worldPosition, 1.0);
#endif

#ifdef DEFAULT
	out_color = vec3(0,0,0);

	vec3 worldPosition = vec3(model * vec4(in_Position, 1.0));
	out_Position = worldPosition;


	out_Normal = mat3(transpose(inverse(model))) * in_Normal;
	out_TexCoord0 = vec2(texture * vec3(in_TexCoord0, 1.0));
	gl_Position = projection * view * vec4(worldPosition, 1.0);
#endif

#ifdef SHADOW
	ShadowCoord = ShadowMatrix * vec4(worldPosition, 1.0);
#endif
}