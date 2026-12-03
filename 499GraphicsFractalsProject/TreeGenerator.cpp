#include "TreeGenerator.h"
#include "Random.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <stdexcept>
#include <utility>

namespace
{
	struct StackFrame
	{
		VertexLayer parent;
		glm::mat4 local;
		int levels;
		int n;
		float girth;
		float deltaX;
		float deltaZ;
		float stride;
	};
}

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

TreeGenerator::TreeGenerator(float radius, int res)
{
	for (int i = 0; i <= res; i++)
	{
		int index = i == res ? 0 : i;
		double angle = index * glm::pi<double>() * 2 / res;
		float x = radius * glm::cos(angle);
		float y = radius * glm::sin(angle);

		m_layerShape.push_back({ x, y });
		m_layerNorms.push_back(glm::normalize(glm::vec2{ x, y }));
	}
	m_lastOffset.resize(m_layerShape.size(), glm::vec2(0.0f));
}

TreeGenerator::TreeGenerator(float side)
{
	m_layerShape =
	{
		{  side,  side },
		{ -side,  side },
		{ -side, -side },
		{  side, -side },
	};

	m_layerNorms =
	{
		glm::normalize(glm::vec2(1,  1)),
		glm::normalize(glm::vec2(-1,  1)),
		glm::normalize(glm::vec2(-1, -1)),
		glm::normalize(glm::vec2(1, -1)),
	};
	m_lastOffset.resize(m_layerShape.size(), glm::vec2(0.0f));
}

// ---------------------------------------------------------------------------
// Private helpers
// ---------------------------------------------------------------------------

void TreeGenerator::cleanup()
{
	m_leafInstances.clear();
	m_data.clear();
	m_indices.clear();
	m_layers.clear();
	m_lastOffset.resize(m_layerShape.size(), glm::vec2(0.0f));
	m_time = 0;
	nextId = 0;
}

void TreeGenerator::addVertsHelper(const glm::mat4& transform, float noise, float v)
{
	const size_t shapeCount = m_layerShape.size();
	const glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(transform)));

	m_data.reserve(m_data.size() + shapeCount);

	for (size_t j = 0; j <= shapeCount; ++j)
	{
		const size_t i = j % shapeCount;

		const float px = m_layerShape[i].x;
		const float pz = m_layerShape[i].y;

		glm::vec2 offset{ 0.f };
		if (m_noiseEnabled)
		{
			constexpr float displacementScale = 0.5f;
			const glm::vec3 pos = glm::vec3(transform * glm::vec4(px * 0.001f, 0.f, pz * 0.001f, 1.f));
			offset = glm::vec2{
				m_noise.compute({ pos, noise }),
				m_noise.compute({ pos, noise + 10.f })
			} * displacementScale;
		}

		const glm::vec3 pos = glm::vec3(transform * glm::vec4(px + offset.x, 0.f, pz + offset.y, 1.f));
		const glm::vec3 norm = glm::normalize(normalMatrix * glm::vec3(-m_layerNorms[i].x, 0.f, -m_layerNorms[i].y));

		float u = 1 - (static_cast<float>(j) / static_cast<float>(shapeCount));
		m_data.push_back({ pos, norm, { u, v } });
	}
}

void TreeGenerator::addIndicesHelper(std::optional<VertexLayer> parent, VertexLayer layer)
{
	if (!parent.has_value())
	{
		return;
	}

	const VertexLayer parentLayer = *parent;
	const size_t layerSize = m_layerShape.size();

	if (m_layerCount > 1)
	{
		for (size_t i = 0; i < layerSize; ++i)
		{
			const size_t ul = layer.indexStart + i;
			const size_t ur = (i < layerSize - 1) ? ul + 1 : layer.indexStart;
			const size_t dl = parentLayer.indexStart + i;
			const size_t dr = (i < layerSize - 1) ? dl + 1 : parentLayer.indexStart;

			m_indices.push_back(ul);
			m_indices.push_back(dl);
			m_indices.push_back(ur);

			m_indices.push_back(ur);
			m_indices.push_back(dl);
			m_indices.push_back(dr);
		}
	}
}

VertexLayer TreeGenerator::addLayer(std::optional<VertexLayer> parent, const glm::mat4& transform,
	float girth, float noise, float textureHeight)
{
	// TODO: texture coords...
	if (parent.has_value())
	{
		VertexLayer parentLayer = *parent;
		if (m_layerShape.size() != parentLayer.indexCount)
		{
			throw std::runtime_error("Error creating tree mesh: parent indices do not align");
		}
	}

	int layerSize = m_layerShape.size();
	int vertexCount = m_data.size();

	VertexLayer layer
	{
		.id = nextId,
		.indexStart = vertexCount,
		.indexCount = layerSize,
	};

	nextId++;

	glm::mat4 t = transform * glm::scale(glm::mat4{ 1 }, glm::vec3(girth, 1, girth));

	float height = t[3].y;

	addVertsHelper(t, noise, height / textureHeight);
	addIndicesHelper(parent, layer);
	m_layerCount++;

	return layer;
}

glm::mat3 TreeGenerator::createLookatMatrix(const glm::vec3& targetUp)
{
	using namespace glm;

	const vec3 forward = { 0, 0, 1 };

	const vec3 Y = targetUp;
	const vec3 X = normalize(cross(forward, Y));
	const vec3 Z = normalize(cross(X, Y));

	return mat3(X, Y, Z);
}

glm::mat3 TreeGenerator::createLookatMatrix(const glm::vec3& target, const glm::vec3& origin)
{
	const glm::vec3 targetUp = glm::normalize(target - origin);
	return createLookatMatrix(targetUp);
}

//=======================================================
// Helpers for generate method
//=======================================================

static glm::mat4 computeOffsetMatrix(const StackFrame& sf, Noise4D& noise)
{
	glm::vec3 position = { sf.local[3] };

	float offsetX = noise.compute(glm::vec4(10.f * position, 0.f));
	float offsetY = noise.compute(glm::vec4(10.f * position, 10.f));

	glm::mat4 offsetMat = glm::translate(glm::mat4(1), glm::vec3{ offsetX, 0, offsetY });

	return offsetMat;
}

static glm::mat4 computeLocalMatrix(const StackFrame& sf
	, const glm::mat4& offsetMatrix
	, int levels
	, float radX)
{
	glm::mat4 outMat = sf.local;

	glm::mat4 tPivotInvX = glm::translate(glm::mat4(1), glm::vec3(-sf.deltaX, 0, 0));
	glm::mat4 tPivotInvZ = glm::translate(glm::mat4(1), glm::vec3(0, 0, -sf.deltaZ));
	glm::mat4 tPivotX = glm::translate(glm::mat4(1), glm::vec3(sf.deltaX, 0, 0));
	glm::mat4 tPivotZ = glm::translate(glm::mat4(1), glm::vec3(0, 0, sf.deltaZ));

	glm::mat4 rotX = glm::rotate(glm::mat4(1), radX, { 0, 0, 1 });
	glm::mat4 rotZ = glm::rotate(glm::mat4(1), radX, { 1, 0, 0 });

	glm::vec3 position = { sf.local[3] };

	/*float offsetX = m_noise.compute(glm::vec4(10.f * position, 0.f));
	float offsetY = m_noise.compute(glm::vec4(10.f * position, 10.f));*/

	//glm::mat4 offsetMat = glm::translate(glm::mat4(1), glm::vec3{ offsetX, 0, offsetY });

	if (sf.levels < levels)
	{
		outMat = outMat * offsetMatrix;
	}

	outMat = outMat * (tPivotInvX * rotX * tPivotX);
	outMat = outMat * (tPivotInvZ * rotZ * tPivotZ);

	return outMat;
}

static float computeGirth(const StackFrame& sf, float factor, float min)
{

	float girth;
	girth = std::max(min, sf.girth * factor);
	return girth;
}

//========================================================

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

std::vector<glm::mat4> TreeGenerator::getLeafInstances()
{
	return m_leafInstances;
}

void TreeGenerator::generateExampleTree(glm::mat4 local, int levels, int n, float girth,
	float deltaX, float deltaZ, float stride,
	float noiseScale, float textureHeight)
{
	cleanup();

	VertexLayer parent = addLayer(std::nullopt, local, girth, noiseScale, textureHeight);

	if (levels <= 0)
	{
		return;
	}

	std::vector<StackFrame> stack{};

	{
		StackFrame s = {
			.parent = parent,
			.local = local,
			.levels = levels,
			.n = n,
			.girth = girth,
			.deltaX = deltaX,
			.deltaZ = deltaZ,
			.stride = stride
		};
		stack.push_back(s);
	}

	while (!stack.empty())
	{
		StackFrame sf = stack.back();
		stack.pop_back();

		if (sf.levels < 1)
		{
			continue;
		}

		sf.parent = addLayer(sf.parent, sf.local, sf.girth, noiseScale, textureHeight);
		float radX = sf.stride / sf.deltaX;
		float theta = Random::nextFloat();

		for (int j{}; j < sf.n; ++j)
		{
			theta += glm::radians(360.f / static_cast<float>(sf.n));

			glm::vec3 position = { sf.local[3] };

			float offsetX = m_noise.compute(glm::vec4(10.f * position, 0.f));
			float offsetY = m_noise.compute(glm::vec4(10.f * position, 10.f));

			glm::mat4 offsetMat = glm::translate(glm::mat4(1), glm::vec3{ offsetX, 0, offsetY });
			sf.local = computeLocalMatrix(sf, offsetMat, levels, radX);
			sf.girth = computeGirth(sf, 0.87, 0.15);

			int branchCount = sf.levels > levels * 4 / 5 ? 4 : 1;
			sf.parent = addLayer(sf.parent, sf.local, sf.girth, noiseScale, textureHeight);
			//=sf.stride = sf.stride / 2;


			if (j > sf.n * 2 / 3)
			{
				float d = Random::nextFloat(-20.f, 45.f) + 90.f;
				theta += glm::radians(360.f / static_cast<float>(branchCount));

				glm::vec3 axis = glm::normalize(glm::vec3(Random::nextFloat(), 0, Random::nextFloat()));

				for (int i{}; i < 2; i++)
				{
					StackFrame s = {
						.parent = sf.parent,
						.local = sf.local
							* glm::rotate(glm::mat4(1), theta * (1 + i), { 0, 1, 0 })
							* glm::rotate(glm::mat4(1), glm::radians(90.f), glm::vec3(1, 0, 0)),
						.levels = sf.levels - 1,
						.n = std::max(sf.n * 2 / 3, 1),
						.girth = sf.girth,
						.deltaX = sf.deltaX / 3,
						.deltaZ = sf.deltaZ * 2 / 3 - 0.1f,
						.stride = sf.stride / 2
					};
					stack.push_back(s);
				}
			}

			if (j == sf.n - 1)
			{
				glm::vec3 axis = glm::normalize(glm::vec3(Random::nextFloat(), 0, Random::nextFloat()));

				for (int i{}; i < branchCount; i++)
				{
					float d = Random::nextFloat(-90.f, 90.f);
					StackFrame s = {
						.parent = sf.parent,
						.local = sf.local * glm::rotate(glm::mat4(1), glm::radians(d), axis),
						.levels = sf.levels - 1,
						.n = std::max(sf.n * 2 / 3, 1),
						.girth = sf.girth,
						.deltaX = sf.deltaX / 2,
						.deltaZ = sf.deltaZ / 2,
						.stride = sf.stride / 2
					};
					stack.push_back(s);
				}

				if (sf.levels < 2 || sf.n <= 1)
				{
					m_leafInstances.push_back(sf.local);
				}
			}
		}
	}
}

size_t TreeGenerator::computeLeafCountProjected(int levels, int n)
{
	size_t count = 0;
	std::vector<std::pair<int, int>> stack{ { levels, n } };

	while (!stack.empty())
	{
		const auto [lvl, cnt] = stack.back();
		stack.pop_back();

		if (lvl < 1) continue;

		if (cnt <= 1 || lvl < 2)
		{
			count++;
			if (cnt <= 1) continue;
		}

		const int next = std::max(cnt * 2 / 3, 1);
		const int branchCount = lvl > levels * 4 / 5 ? 4 : 1;

		const int downCount = std::max(cnt - 1 - cnt * 2 / 3, 0);
		for (int k = 0; k < downCount; ++k) stack.push_back({ lvl - 1, next });

		for (int k = 0; k < branchCount; ++k) stack.push_back({ lvl, next });
	}

	return std::max(static_cast<size_t>(535), static_cast<size_t>(count));
}

Mesh TreeGenerator::getMesh()
{
	Mesh m{};
	m.m_data = m_data;
	m.m_indices = m_indices;

	return m;
}
//
//void generateExampleTree(glm::mat4 local, int levels, int n, glm::vec3 scale, float deltaX, float deltaZ, float stride, float noiseScale, float textureHeight)
//{
//	cleanup();
//
//	size_t vertexCount = 0;
//	VertexLayer parent = addLayer(std::nullopt, local * glm::scale(glm::mat4(1), scale), noiseScale, textureHeight);
//
//	if (levels <= 0)
//	{
//		return;
//	}
//
//	struct StackFrame
//	{
//		VertexLayer parent;
//		glm::mat4 local;
//		int levels;
//		int n;
//		glm::vec3 scale;
//		float deltaX;
//		float deltaZ;
//		float stride;
//	};
//
//	std::vector<StackFrame> stack{};
//
//	{
//		StackFrame s = {
//			.parent = parent,
//			.local = local,
//			.levels = levels,
//			.n = n,
//			.scale = scale,
//			.deltaX = deltaX,
//			.deltaZ = deltaZ,
//			.stride = stride
//		};
//		stack.push_back(s);
//	}
//
//
//	while (!stack.empty())
//	{
//		StackFrame sf = stack.back();
//		stack.pop_back();
//
//		if (sf.levels < 1)
//		{
//			continue;
//		}
//
//		sf.parent = addLayer(sf.parent, sf.local * glm::scale(glm::mat4(1), sf.scale), noiseScale, textureHeight);
//		float radX = sf.stride / sf.deltaX;
//		float theta = Random::nextFloat();
//
//		float scaleFactor = 0.2f;
//		for (int j{}; j < sf.n; ++j)
//		{
//
//			theta += glm::radians(360.f / static_cast<float>(sf.n));
//
//			glm::mat4 tPivotInvX = glm::translate(glm::mat4(1), glm::vec3(-sf.deltaX, 0, 0));
//			glm::mat4 tPivotInvZ = glm::translate(glm::mat4(1), glm::vec3(0, 0, -sf.deltaZ));
//			glm::mat4 tPivotX = glm::translate(glm::mat4(1), glm::vec3(sf.deltaX, 0, 0));
//			glm::mat4 tPivotZ = glm::translate(glm::mat4(1), glm::vec3(0, 0, sf.deltaZ));
//
//			glm::mat4 rotX = glm::rotate(glm::mat4(1), radX, { 0,0,1 });
//			glm::mat4 rotZ = glm::rotate(glm::mat4(1), radX, { 1,0,0 });
//
//			glm::vec3 position = { sf.local[3] };
//
//			float offsetX = m_noise.compute(glm::vec4(10.f * position, 0.f));
//			float offsetY = m_noise.compute(glm::vec4(10.f * position, 10.f));
//
//			glm::mat4 offsetMat = glm::translate(glm::mat4(1), glm::vec3{ offsetX, 0,offsetY });
//
//			if (sf.levels < levels)
//			{
//				sf.local = sf.local * offsetMat;
//			}
//
//			sf.local = sf.local * (tPivotInvX * rotX * tPivotX);
//			sf.local = sf.local * (tPivotInvZ * rotZ * tPivotZ);
//
//			float t = static_cast<float>(j + 1) / static_cast<float>(sf.n + 1);
//
//			scaleFactor = 0.2f + 1 / (10 * (2 * t * glm::sqrt(t) + 0.1f));
//
//			constexpr float minGirth = 0.1f;
//
//			glm::vec3 scaleTemp{};
//
//			if (glm::length(sf.scale) < minGirth)
//			{
//				scaleTemp = sf.scale;
//			}
//			else
//			{
//				scaleTemp = sf.scale * scaleFactor;
//			}
//
//			int branchCount = sf.levels > levels * 4 / 5 ? 4 : 1;
//			sf.parent = addLayer(sf.parent, sf.local * glm::scale(glm::mat4(1), scaleTemp), noiseScale, textureHeight);
//
//			if (j > sf.n * 2 / 3)
//			{
//				float d = Random::nextFloat(-20.f, 45.f) + 90.f;
//				theta += glm::radians(360.f / static_cast<float>(branchCount));
//
//				glm::vec3 axis = glm::normalize(glm::vec3(Random::nextFloat(), 0, Random::nextFloat()));
//
//				for (int i{}; i < 2; i++)
//				{
//					StackFrame s = { .parent = sf.parent, .local = sf.local * glm::rotate(glm::mat4(1), theta * (1 + i), {0,1,0}) * glm::rotate(glm::mat4(1), glm::radians(90.f), glm::vec3(1,0,0)),
//						.levels = sf.levels - 1,
//						.n = std::max(sf.n * 2 / 3, 1),
//						.scale = scaleTemp,
//						.deltaX = sf.deltaX / 3,
//						.deltaZ = sf.deltaZ * 2 / 3 - 0.1f,
//						.stride = sf.stride / 2
//					};
//					stack.push_back(s);
//				}
//
//			}
//
//			if (j == sf.n - 1)
//			{
//
//				glm::vec3 axis = glm::normalize(glm::vec3(Random::nextFloat(), 0, Random::nextFloat()));
//
//				for (int i{}; i < branchCount; i++)
//				{
//					float d = Random::nextFloat(-90.f, 90.f);
//					StackFrame s = {
//						.parent = sf.parent,
//						.local = sf.local * glm::rotate(glm::mat4(1), glm::radians(d), axis),
//						.levels = sf.levels - 1,
//						.n = std::max(sf.n * 2 / 3, 1),
//						.scale = scaleTemp,
//						.deltaX = sf.deltaX / 2,
//						.deltaZ = sf.deltaZ / 2,
//						.stride = sf.stride / 2
//					};
//					stack.push_back(s);
//				}
//
//				if (sf.levels < 2 || sf.n <= 1)
//				{
//					m_leafInstances.push_back(sf.local);
//				}
//			}
//		}
//
//	}
//}
