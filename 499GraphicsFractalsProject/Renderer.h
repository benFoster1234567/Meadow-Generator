#pragma once
#include "Material.h"
#include "SparseSet.h"
#include "MeshLoader.h"
#include "Transform.h"
#include "ShadowFBO.h"
#include <array>
#include <string_view>
#include "Camera.h"
#include "MeshLoaderInstanced.h"
#include <deque>

#include "RendererIDs.h"
#include "Renderable.h"
#include "AnimatedNoise.h"
#include "Random.h"

/*
 *
 * What objects do we need to render?
 * grass, flowers, trees, ground, leaves.
 *
 * What changes meshes/glbuffersubdata? trees, leaves.
 *
 * entity -> flags? could be
 * 	-> instanced
 * 	-> uniforms
 *
 * get entities we change,
 *  - changeInstances
 *  - changeMesh
 *  - upload changes
 *
 * stage shader
 * - set camera uniforms
 * - get all mesh loaders that use this shader
 * - set the subroutines
 * - for each mesh loader in here...
 * 	- get corresponding entities
 * 		- set uniforms
 * 			- materials, transform, etc..
 * 			- draw each entity
 *
 * How will we change the instances for only instanced entities/render passes?
 *
 * sparse sets of entity-owned components?
 *
 * SparseSet<InstanceData> instanceData ---- entityID -> data
 * SparseSet<Transform> transforms ----- entityID -> transform
 *
 * arrays of shared components:
 * Materials, Meshes, GpuMeshes
 *
 * Future requirements will include: shadows, shadow optimizations
 */
#define BIT(x) (1U << (x))

enum class RendererState
{
	Configure,
	Draw
};

enum class RenderPassFlags : uint8_t
{
	None = 0,
	SendAnimatedNoise = BIT(0),
	SendMaps = BIT(1),
	SendMaterials = BIT(2),
	SendTextureScale = BIT(3)
};

constexpr RenderPassFlags operator&(RenderPassFlags a, RenderPassFlags b) noexcept {
	return static_cast<RenderPassFlags>(static_cast<uint8_t>(a) & static_cast<uint8_t>(b));
}

constexpr RenderPassFlags operator|(RenderPassFlags a, RenderPassFlags b) noexcept {
	return static_cast<RenderPassFlags>(static_cast<uint8_t>(a) | static_cast<uint8_t>(b));
}

struct RenderPass
{
	ShaderID shader{};
	bool isInstanced{};
	RenderPassFlags flags{ RenderPassFlags::None };
	std::vector<RenderableID> renderables{};
};

enum class ShadowType : unsigned int
{
	Basic,
	PCF,
	Random,
	Count
};



class Renderer
{
public:
	static constexpr size_t MaxSharedComponentCount = 100;

	ShaderID addShader(std::string_view vertexFile, std::string_view fragFile);
	ShaderID addShader(std::pair<std::string_view, std::string_view> filenames)
	{
		return addShader(filenames.first, filenames.second);
	}
	ShaderID addShader(ShaderConfig config)
	{
		ShaderID id = m_shaders.size();
		m_shaders.emplace_back();


		if (!m_shaders.back().loadShader(config))
		{
			throw std::runtime_error("addShader failed for "
				+ std::string(config.m_vertexFilePath) + " and "
				+ std::string(config.m_fragmentFilePath));
		}

		return id;
	}


	RenderableID addRenderable(Renderable&& renderable);
	void setTransform(RenderableID id, const Transform& transform);
	Transform& getTransform(RenderableID id);

	void attachRenderableToRenderPass(RenderPassID pass, RenderableID renderable);
	MeshLoaderID getRenderableMesh(RenderableID renderable) { return m_renderables[renderable].mesh; }

	RenderPassID addRenderPass(ShaderID shader, bool isInstanced, RenderPassFlags flags = RenderPassFlags::SendMaterials)
	{
		RenderPassID id = m_renderPasses.size();
		RenderPass renderPass{ .shader = shader, .isInstanced = isInstanced, .flags = flags };
		m_renderPasses.push_back(renderPass);

		return id;
	}

	void switchShadowType()
	{
		unsigned int current = static_cast<unsigned int>(m_selectedShadowType) + 1;
		unsigned int count = static_cast<unsigned int>(ShadowType::Count);
		m_selectedShadowType = static_cast<ShadowType>(current % count);
	}

	unsigned int shadowType() const { return static_cast<unsigned int>(m_selectedShadowType); }

	MeshLoaderID loadMesh(const Mesh& mesh);
	MeshLoaderID loadMeshInstanced(const Mesh& mesh);

	void changeMesh(MeshLoaderID id, Mesh mesh);
	void changeInstances(MeshLoaderID id, const std::vector<glm::mat4>& instances);

	void initialize();

	void blurPass(Camera& camera);

	void draw(Camera& camera, float windowWidth, float windowHeight);
	void updateNoise(float deltaTime)
	{
		m_noise.updateNoiseTexture(deltaTime);
	}
	void setLight(const Light& light)
	{
		m_light = light;
	}


	void onResize(int width, int height)
	{
		glDeleteFramebuffers(1, &m_deferredFBO);
		glDeleteRenderbuffers(1, &m_depthBuf);

		GLuint textures[] = { m_posTex, m_normTex, m_diffuseTex, m_ambientTex, m_specTex };
		glDeleteTextures(5, textures);

		setupDeferredRendering(width, height);
		glActiveTexture(GL_TEXTURE0);

	}

	void setPass(unsigned int passNum)
	{
		m_passToRender = passNum;
	}

private:
	SparseSet<MeshLoader> m_meshLoaders{};
	SparseSet<MeshLoaderInstanced> m_meshLoadersInstanced{};
	
	GLuint m_emptyVAO{};

	Light m_light{};

	std::vector<Shader> m_shaders{};

	ShadowFBO m_shadowFBO{};
	GLuint m_jitterTexture{};
	glm::vec3 m_jitterSize{};

	//deferred shading

	GLuint m_passToRender{4}; //1 -> 4

	GLuint m_depthBuf{}, m_posTex{}, m_normTex, m_diffuseTex{}, m_ambientTex{}, m_specTex{}, m_deferredFBO{}, m_aoTex{}, m_blurTex{};

	GLuint m_ssaoFBO{};

	GLuint m_sampleKernelTex{};

	void createRandTex(size_t size = 4);

	void createGBufTex(GLenum texUnit, GLenum format, GLuint& texId, int width, int height)
	{
		glActiveTexture(texUnit);
		glGenTextures(1, &texId);
		glBindTexture(GL_TEXTURE_2D, texId);
		glTexStorage2D(GL_TEXTURE_2D, 1, format, width, height);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
			GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER,
			GL_NEAREST);
	}

	void setupDeferredRendering(int width, int height);

	//

	void generateJitterTexture(int size, int samplesU, int samplesV)
	{
		using namespace glm;
		int samples = samplesU * samplesV;
		m_jitterSize = { size,size,samples / 2 };
		int bufSize = size * size * samples * 2;
		float* data = new float[bufSize];

		for (int i = 0; i < size; i++) {
			for (int j = 0; j < size; j++) {
				for (int k = 0; k < samples; k += 2) {
					int x1, y1, x2, y2;
					x1 = k % (samplesU);
					y1 = (samples - 1 - k) / samplesU;
					x2 = (k + 1) % samplesU;
					y2 = (samples - 1 - k - 1) / samplesU;

					vec4 v;
					// Center on grid and jitter
					v.x = (x1 + 0.5f) + Random::nextFloat(-.5f, .5f);
					v.y = (y1 + 0.5f) + Random::nextFloat(-.5f, .5f);
					v.z = (x2 + 0.5f) + Random::nextFloat(-.5f, .5f);
					v.w = (y2 + 0.5f) + Random::nextFloat(-.5f, .5f);

					// Scale between 0 and 1
					v.x /= samplesU;
					v.y /= samplesV;
					v.z /= samplesU;
					v.w /= samplesV;

					// Warp to disk
					int cell = ((k / 2) * size * size + j * size + i) * 4;
					data[cell + 0] = sqrtf(v.y) * cosf(2 * glm::pi<float>() * v.x);
					data[cell + 1] = sqrtf(v.y) * sinf(2 * glm::pi<float>() * v.x);
					data[cell + 2] = sqrtf(v.w) * cosf(2 * glm::pi<float>() * v.z);
					data[cell + 3] = sqrtf(v.w) * sinf(2 * glm::pi<float>() * v.z);
				}
			}
		}

		glActiveTexture(GL_TEXTURE1);

		glGenTextures(1, &m_jitterTexture);

		glBindTexture(GL_TEXTURE_3D, m_jitterTexture);
		glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA32F, size, size, samples / 2, 0, GL_RGBA, GL_FLOAT, data);
		glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		delete[] data;
	}

	RendererState m_state = RendererState::Configure;
	AnimatedNoise m_noise{};
	GLuint m_noiseMap{};

	MeshLoaderID m_nextMesh = 1;

	std::vector<Renderable> m_renderables{};
	std::vector<RenderPass> m_renderPasses{};

	void drawRenderable(Renderable& renderable, Shader& shader, RenderPassFlags flags);
	void drawRenderable(Renderable& renderable);

	void drawScene(GLuint pass
		, const glm::mat4& view
		, const glm::mat4& projection
		, const glm::vec3& viewPosition
		, float windowWidth
		, float windowHeight
		, std::function<void(Shader& shader)> setup);

	void shadowPass(Camera& camera, const glm::mat4& lightProj, const glm::mat4& lightView, float windowWidth, float windowHeight);

	void ambientOcclusionPass(Camera& camera, float windowWidth, float windowHeight);

	void pass1(Camera& camera, const glm::mat4& shadowMatrix, float windowWidth, float windowHeight)
	{
		glBindFramebuffer(GL_FRAMEBUFFER, m_deferredFBO);

		glClearColor(0.f, 0.f, 0.f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		drawScene(1, camera.view()
			, camera.projection()
			, camera.eye()
			, windowHeight
			, windowWidth
			, [&](Shader& shader)
			{
				shader.setMat4("ShadowMatrix", shadowMatrix);
				shader.setUInt("shadowType", static_cast<unsigned int>(m_selectedShadowType));
			});

		glBindFramebuffer(GL_FRAMEBUFFER, 0);
	}

	void pass4(Camera& camera, const glm::mat4& shadowMatrix)
	{
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		Shader& shader = m_shaders[0];
		shader.useShader();
	
		glClearColor(0.72f, 0.75f, 0.92f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);

		glActiveTexture(GL_TEXTURE5); glBindTexture(GL_TEXTURE_2D, m_posTex);
		glActiveTexture(GL_TEXTURE6); glBindTexture(GL_TEXTURE_2D, m_normTex);
		glActiveTexture(GL_TEXTURE7); glBindTexture(GL_TEXTURE_2D, m_diffuseTex);
		glActiveTexture(GL_TEXTURE8); glBindTexture(GL_TEXTURE_2D, m_ambientTex);
		glActiveTexture(GL_TEXTURE9); glBindTexture(GL_TEXTURE_2D, m_specTex);
		glActiveTexture(GL_TEXTURE10); glBindTexture(GL_TEXTURE_2D, m_blurTex);

		shader.setUInt("pass", 4);

		shader.setUInt("passCutoff", m_passToRender);
		shader.setVec3("offsetTexSize", m_jitterSize);
		shader.setMat4("view", camera.view());
		shader.setMat4("projection", camera.projection());
		shader.setVec3("viewPosition", camera.eye());
		shader.setFloat("radius", 1.f / 512.f);
		shader.setMat4("ShadowMatrix", shadowMatrix);
		shader.setUInt("shadowType", static_cast<unsigned int>(m_selectedShadowType));

		glBindVertexArray(m_emptyVAO);
		glDrawArrays(GL_TRIANGLES, 0, 3);


	}

	ShadowType m_selectedShadowType{ 0 };

	const glm::mat4 m_shadowMatrix
	{
		glm::vec4(0.5f, 0.0f, 0.0f, 0.0f),
		glm::vec4(0.0f, 0.5f, 0.0f, 0.0f),
		glm::vec4(0.0f, 0.0f, 0.5f, 0.0f),
		glm::vec4(0.5f, 0.5f, 0.5f, 1.0f)
	};

	void sendLightToShaders(const Light& light)
	{
		for (auto& shader : m_shaders)
		{
			m_light = light;
			shader.setLight(light);
		}
	}
};
