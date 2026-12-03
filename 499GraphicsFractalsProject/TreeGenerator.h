#pragma once
#include "Mesh.h"
#include "SparseSet.h"
#include "Noise.h"
#include <glm/glm.hpp>
#include <optional>
#include <vector>

struct VertexLayer
{
	int id;
	int indexStart;
	int indexCount;
};

class TreeGenerator
{
public:
	TreeGenerator(float radius, int res);
	explicit TreeGenerator(float side);

	std::vector<glm::mat4> getLeafInstances();

	void generateExampleTree(glm::mat4 local, int levels, int n, float girth,
		float deltaX, float deltaZ, float stride,
		float noiseScale, float textureHeight);

	size_t computeLeafCountProjected(int levels, int n);

	Mesh getMesh();

private:
	void cleanup();

	void addVertsHelper(const glm::mat4& transform, float noise, float v);
	void addIndicesHelper(std::optional<VertexLayer> parent, VertexLayer layer);
	VertexLayer addLayer(std::optional<VertexLayer> parent, const glm::mat4& transform,
		float girth, float noise, float textureHeight);

	glm::mat3 createLookatMatrix(const glm::vec3& targetUp);
	glm::mat3 createLookatMatrix(const glm::vec3& target, const glm::vec3& origin);

private:
	std::vector<glm::vec2> m_layerShape{};
	std::vector<glm::vec2> m_layerNorms{};
	std::vector<glm::mat4> m_leafInstances{};

	SparseSet<VertexLayer> m_layers{};

	std::vector<VertexData> m_data{};
	std::vector<unsigned int> m_indices{};

	float m_time{};

	int nextId = 0;
	bool m_noiseEnabled{ true };
	Noise4D m_noise{};

	size_t m_layerCount{ 0 };

	std::vector<glm::vec2> m_lastOffset{};
};