#version 430 core

layout (location = 0) in vec3 in_Position;
layout (location = 1) in vec3 in_Normal;
layout (location = 2) in vec2 in_TexCoord0;

layout (location = 0) out vec3 out_Position;
layout (location = 1) out vec3 out_Normal;
layout (location = 2) out vec2 out_TexCoord0;
layout (location = 3) out vec3 out_color;

out vec4 ShadowCoord;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform mat4 ShadowMatrix;
uniform mat3 texture;

void main() 
{
	out_color = vec3(0,0,0);

	vec3 worldPosition = vec3(model * vec4(in_Position, 1.0));
	out_Position = worldPosition;

	ShadowCoord = ShadowMatrix * vec4(worldPosition, 1.0);

	out_Normal = mat3(transpose(inverse(model))) * in_Normal;
	out_TexCoord0 = vec2(texture * vec3(in_TexCoord0, 1.0));
	gl_Position = projection * view * vec4(worldPosition, 1.0);
}