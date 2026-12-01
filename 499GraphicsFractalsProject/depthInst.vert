#version 430 core

layout (location=0) in vec3 VertexPosition;
layout (location=1) in vec3 VertexNormal;
layout (location = 2) in vec2 in_TexCoord0;
layout (location = 3) in mat4 in_InstanceData;


uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main()
{
	mat4 m = in_InstanceData;
	
	m[0].w = 0.0;
	m[1].w = 0.0;
	m[2].w = 0.0;
	m[3].w = 1.0;

	mat4 worldModel = m * model;

	gl_Position = projection * view * worldModel * vec4(VertexPosition, 1.0);
}
