#include "Renderer.h"

ShaderID Renderer::addShader(std::string_view vertexFile, std::string_view fragFile)
{
	ShaderID id = m_shaders.size();
	m_shaders.emplace_back();

	if (!m_shaders.back().loadShader(vertexFile, fragFile))
	{
		throw std::runtime_error("addShader failed for "
			+ std::string(vertexFile) + " and "
			+ std::string(fragFile));
	}

	return id;
}

RenderableID Renderer::addRenderable(Renderable&& renderable)
{
	RenderableID id = m_renderables.size();
	m_renderables.emplace_back(std::move(renderable));
	m_renderables.back().id = id;
	return id;
}

void Renderer::setTransform(RenderableID id, const Transform& transform)
{
	m_renderables.at(id).transform = transform;
}

Transform& Renderer::getTransform(RenderableID id)
{
	return m_renderables.at(id).transform;
}

void Renderer::attachRenderableToRenderPass(RenderPassID pass, RenderableID renderable)
{
	m_renderPasses[pass].renderables.push_back(renderable);
}

MeshLoaderID Renderer::loadMesh(const Mesh& mesh)
{
	MeshLoaderID id = m_nextMesh;
	m_nextMesh++;
	m_meshLoaders.insert(id, MeshLoader(mesh));
	return id;
}

MeshLoaderID Renderer::loadMeshInstanced(const Mesh& mesh)
{
	MeshLoaderID id = m_nextMesh;
	m_nextMesh++;
	m_meshLoadersInstanced.insert(id, MeshLoaderInstanced(mesh));
	return id;
}

void Renderer::changeMesh(MeshLoaderID id, Mesh mesh)
{
	if (m_meshLoaders.contains(id))
	{
		m_meshLoaders.get(id).changeMesh(std::move(mesh));
		return;
	}

	if (m_meshLoadersInstanced.contains(id))
	{
		m_meshLoadersInstanced.get(id).changeMesh(std::move(mesh));
		return;
	}

	throw std::out_of_range("Mesh loader ID does not exist");
}

void Renderer::changeInstances(MeshLoaderID id, const std::vector<glm::mat4>& instances)
{
	if (!m_meshLoadersInstanced.contains(id))
	{
		throw std::out_of_range("Instanced mesh loader ID does not exist");
	}

	m_meshLoadersInstanced.get(id).changeInstances(instances);
}

void Renderer::initialize()
{

	if (m_state >= RendererState::Draw)
	{
		throw std::runtime_error("Renderer has already been initialized");
	}

	m_noiseMap = m_noise.generateNoiseTexture(32);

	for (auto& s : m_shaders)
	{
		s.useShader();
		s.setLight(m_light);
	}

	for (auto& m : m_meshLoaders)
	{
		m.initialize();
	}

	for (auto& m : m_meshLoadersInstanced)
	{
		m.initialize();
	}


	m_shadowFBO.setUpFBO();
	generateJitterTexture(64, 4, 8);

	for (auto& shader : m_shaders)
	{

		shader.bindTexture("ShadowMap", 3, m_shadowFBO.depthTex());
		shader.bindTexture3D("offsetTex", 4, m_jitterTexture);
	}
}



void Renderer::drawRenderable(Renderable& renderable, Shader& shader, RenderPassFlags flags)
{
	bool sendMaterials = (RenderPassFlags::SendMaterials & flags) != RenderPassFlags::None;
	bool sendMaps = (RenderPassFlags::SendMaps & flags) != RenderPassFlags::None;
	bool sendNoise = (RenderPassFlags::SendAnimatedNoise & flags) != RenderPassFlags::None;

	if (sendNoise)
	{
		shader.bindTexture("noiseTexture", 2, m_noiseMap);
	}

	if (sendMaterials)
	{
		shader.setMaterial(renderable.material, sendMaps);
		shader.setMat3("texture", renderable.textureScale);
	}

	if (renderable.isInstanced)
	{
		m_meshLoadersInstanced.get(renderable.mesh).draw();
	}

	else
	{
		m_meshLoaders.get(renderable.mesh).draw();
	}
}

void Renderer::drawRenderable(Renderable& renderable)
{
	if (renderable.isInstanced)
	{
		m_meshLoadersInstanced.get(renderable.mesh).draw();
	}

	else
	{
		m_meshLoaders.get(renderable.mesh).draw();
	}
}

void Renderer::drawScene(
	GLuint pass,
	const glm::mat4& view,
	const glm::mat4& projection,
	const glm::vec3& viewPosition,
	float windowWidth,
	float windowHeight,
	std::function<void(Shader& shader)> setup = {})
{
	for (size_t rp = 0; rp < m_renderPasses.size(); ++rp)
	{
		const RenderPass& renderPass = m_renderPasses[rp];
		auto& shader = m_shaders[renderPass.shader];
		shader.useShader();

		if (pass == 0) shader.setUInt("depth", 1);
		else shader.setUInt("depth", 0);

		shader.setVec3("offsetTexSize", m_jitterSize);
		shader.setMat4("view", view);
		shader.setMat4("projection", projection);
		shader.setVec3("viewPosition", viewPosition);
		shader.setFloat("radius", 1.f / 512.f);
		setup(shader);
		for (size_t rid = 0; rid < renderPass.renderables.size(); ++rid)
		{
			Renderable& renderable = m_renderables[renderPass.renderables[rid]];
			renderable.setupDraw();
			shader.setMat4("model", renderable.transform.matrix());
			if (pass > 0) drawRenderable(renderable, shader, renderPass.flags);
			else drawRenderable(renderable, shader, RenderPassFlags::SendAnimatedNoise);
		}
	}

}

void Renderer::shadowPass(Camera& camera
	, const glm::mat4& lightProj
	, const glm::mat4& lightView
	, float windowWidth
	, float windowHeight)
{
	const glm::mat4 shadowMatrix = m_shadowMatrix * lightProj * lightView;

	if (true)
	{
		m_shadowFBO.bind();
		m_shadowFBO.setViewport();
		m_shadowFBO.enableCullFace();
		m_shadowFBO.clearBuffer();
		glEnable(GL_POLYGON_OFFSET_FILL);
		glPolygonOffset(2.f, 10.0f);

		drawScene(0, lightView, lightProj
			, camera.eye()
			, windowWidth
			, windowHeight
			, [](Shader&) {}
		);

		glDisable(GL_POLYGON_OFFSET_FILL);
		m_shadowFBO.unbind();
		glDisable(GL_CULL_FACE);
		glViewport(0, 0, windowWidth, windowHeight);
	}
}

void Renderer::draw(Camera& camera, float windowWidth, float windowHeight)
{

	//shadow pass
	float aspect = windowWidth / windowHeight;
	float cameraRadius = std::clamp(camera.viewDistance(), 6.f, 50.f);
	const glm::vec3 lightDir = glm::normalize(m_light.position);
	const glm::mat4 lightView = glm::lookAt(lightDir * 50.f, glm::vec3(0.f), glm::vec3(0, 1, 0));
	float far = 0;
	far = (2 + (glm::radians(90.f) - camera.pitch())) * camera.viewDistance() * 8;
	const glm::mat4 lightProjection = glm::ortho(-cameraRadius, cameraRadius, -cameraRadius, cameraRadius, 1.f, far);
	const glm::mat4 shadowMatrix = m_shadowMatrix * lightProjection * lightView;
	
	shadowPass(camera, lightProjection, lightView, windowWidth, windowHeight);

	//renderPass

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

}
