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


static glm::vec3 uniformHemisphere()
{
	float z = Random::nextFloat(0.15f, 1.f);
	float phi = Random::nextFloat(0.f, glm::two_pi<float>());
	float r = std::sqrt(1.f - z * z);

	return { r * std::cos(phi), r * std::sin(phi), z };
}

static glm::vec3 uniformCircle()
{
	float phi = Random::nextFloat(0.f, glm::two_pi<float>());
	return { std::cos(phi), std::sin(phi), 0.f };
}

static std::vector<float> createSampleKernel(int kernSize = 64)
{
	std::vector<float> kern(3 * kernSize);

	for (size_t i{}; i < kernSize; ++i)
	{
		glm::vec3 randDir = uniformHemisphere();
		float scale = ((float)(i * i)) / (kernSize * kernSize);

		randDir *= scale;

		kern[i * 3 + 0] = randDir.x;
		kern[i * 3 + 1] = randDir.y;
		kern[i * 3 + 2] = randDir.z;
	}

	return kern;
}

void Renderer::createRandTex(size_t size)
{
	std::vector<GLfloat> randDirections(3 * size * size);
	for (size_t i = 0; i < size * size; i++) {
		glm::vec3 v = uniformCircle();
		randDirections[i * 3 + 0] = v.x;
		randDirections[i * 3 + 1] = v.y;
		randDirections[i * 3 + 2] = v.z;
	}

	glGenTextures(1, &m_sampleKernelTex);
	glActiveTexture(GL_TEXTURE11);
	glBindTexture(GL_TEXTURE_2D, m_sampleKernelTex);
	glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGB16F, size, size);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, size, size, GL_RGB, GL_FLOAT, randDirections.data());

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
}

void Renderer::setupDeferredRendering(int width, int height)
{

	glGenFramebuffers(3, m_passFBOs);
	glBindFramebuffer(GL_FRAMEBUFFER, m_passFBOs[PassFBO::GBuffer]);

	glGenRenderbuffers(1, &m_depthBuf);
	glBindRenderbuffer(GL_RENDERBUFFER, m_depthBuf);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT, width, height);

	createGBufTex(GL_TEXTURE5, GL_RGB32F, m_posTex, width, height);
	createGBufTex(GL_TEXTURE6, GL_RGBA32F, m_normTex, width, height);
	createGBufTex(GL_TEXTURE7, GL_RGBA32F, m_diffuseTex, width, height);
	createGBufTex(GL_TEXTURE8, GL_RGB32F, m_ambientTex, width, height);
	createGBufTex(GL_TEXTURE9, GL_RGB32F, m_specTex, width, height);
	
	createGBufTex(GL_TEXTURE10, GL_R32F, m_aoTex, width, height);
	createGBufTex(GL_TEXTURE10, GL_R32F, m_blurTex, width, height);

	createGBufTex(GL_TEXTURE14, GL_RGBA32F, m_fxaaTex, width, height);

	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_depthBuf);

	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_posTex, 0);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, m_normTex, 0);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, GL_TEXTURE_2D, m_diffuseTex, 0);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT3, GL_TEXTURE_2D, m_ambientTex, 0);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT4, GL_TEXTURE_2D, m_specTex, 0);

	GLenum drawBuffers[] = { GL_NONE
		, GL_COLOR_ATTACHMENT0
		, GL_COLOR_ATTACHMENT1
		, GL_COLOR_ATTACHMENT2
		, GL_COLOR_ATTACHMENT3
		, GL_COLOR_ATTACHMENT4
		, GL_NONE
		, GL_NONE};

	glDrawBuffers(8, drawBuffers);

	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	//////////////////////////////////////////////////////////////////////

	glBindFramebuffer(GL_FRAMEBUFFER, m_passFBOs[PassFBO::SSAO]);

	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_aoTex, 0);

	GLenum drawBuffers2[] = { GL_NONE
		, GL_NONE
		, GL_NONE
		, GL_NONE
		, GL_NONE
		, GL_NONE
		, GL_COLOR_ATTACHMENT0
		, GL_NONE};

	glDrawBuffers(8, drawBuffers2);

	//////////////////////////////////////////////////////////////////////

	glBindFramebuffer(GL_FRAMEBUFFER, m_passFBOs[PassFBO::FXAA]);
	
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_fxaaTex, 0);

	GLenum drawBuffers3[] = { GL_NONE
	, GL_NONE
	, GL_NONE
	, GL_NONE
	, GL_NONE
	, GL_NONE
	, GL_NONE 
	, GL_COLOR_ATTACHMENT0 };

	glDrawBuffers(8, drawBuffers3);

	glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::generateJitterTexture(int size, int samplesU, int samplesV)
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

	glGenVertexArrays(1, &m_emptyVAO);

	generateJitterTexture(64, 4, 8);

	const size_t kernelSize = 64;

	auto sampleKernel = createSampleKernel(kernelSize);

	for (auto& shader : m_shaders)
	{
		shader.bindTexture("ShadowMap", 3, m_shadowFBO.depthTex());
		shader.bindTexture3D("offsetTex", 4, m_jitterTexture);
		shader.setVec3("SampleKernel", kernelSize, sampleKernel.data());
	}

	setupDeferredRendering(1000, 700);
	createRandTex(4);
	glActiveTexture(GL_TEXTURE0);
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
		
		shader.setUInt("pass", pass);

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

void Renderer::pass0(Camera& camera
	, const glm::mat4& lightProj
	, const glm::mat4& lightView
	, float windowWidth
	, float windowHeight)
{
	//pass 0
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

void Renderer::pass2(Camera& camera, float windowWidth, float windowHeight)
{
	//pass 2
	//glDisable(GL_DEPTH_TEST);
	//SSAO
	glBindFramebuffer(GL_FRAMEBUFFER, m_passFBOs[PassFBO::SSAO]);
	if (m_passToRender == 2) glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_aoTex, 0);
	Shader& shader = m_shaders[0];
	shader.useShader();

	glClearColor(0.72f, 0.75f, 0.92f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);

	glActiveTexture(GL_TEXTURE5); glBindTexture(GL_TEXTURE_2D, m_posTex);
	glActiveTexture(GL_TEXTURE6); glBindTexture(GL_TEXTURE_2D, m_normTex);
	glActiveTexture(GL_TEXTURE7); glBindTexture(GL_TEXTURE_2D, m_diffuseTex);
	glActiveTexture(GL_TEXTURE8); glBindTexture(GL_TEXTURE_2D, m_ambientTex);
	glActiveTexture(GL_TEXTURE9); glBindTexture(GL_TEXTURE_2D, m_specTex);
	glActiveTexture(GL_TEXTURE10); glBindTexture(GL_TEXTURE_2D, m_aoTex);

	shader.setUInt("pass", 2);
	shader.setUInt("passCutoff", m_passToRender);

	shader.setVec3("offsetTexSize", m_jitterSize);
	shader.setMat4("view", camera.view());
	shader.setMat4("projection", camera.projection());
	shader.setFloat("AORadius", 0.15);

	glBindVertexArray(m_emptyVAO);
	glDrawArrays(GL_TRIANGLES, 0, 3);

}

void Renderer::pass1(Camera& camera, const glm::mat4& shadowMatrix, float windowWidth, float windowHeight)
{
	//GBuffer
	glBindFramebuffer(GL_FRAMEBUFFER, m_passFBOs[PassFBO::GBuffer]);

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

void Renderer::pass4(Camera& camera, const glm::mat4& shadowMatrix)
{
	glBindFramebuffer(GL_FRAMEBUFFER, m_passFBOs[PassFBO::FXAA]);
	if (m_passToRender == 4) glBindFramebuffer(GL_FRAMEBUFFER, 0);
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


void Renderer::pass3(Camera& camera)
{
	//pass 3
	//blur
	if (m_passToRender == 3) glBindFramebuffer(GL_FRAMEBUFFER, 0);
	//glBindFramebuffer(GL_FRAMEBUFFER, m_passFBOs[PassFBO::SSAO]);
	Shader& shader = m_shaders[0];
	shader.useShader();

	//glClearColor(0.72f, 0.75f, 0.92f, 1.0f);
	//glClear(GL_COLOR_BUFFER_BIT);

	shader.setUInt("pass", 3);
	shader.setUInt("passCutoff", m_passToRender);

	shader.setVec3("offsetTexSize", m_jitterSize);
	shader.setMat4("view", camera.view());
	shader.setMat4("projection", camera.projection());
	shader.setFloat("AORadius", 0.5);

	shader.setTexture(10, m_aoTex);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_blurTex, 0);

	glBindVertexArray(m_emptyVAO);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glEnable(GL_DEPTH_TEST);
}

void Renderer::pass5()
{
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	Shader& shader = m_shaders[0];
	shader.useShader();

	shader.setUInt("pass", 5);

	shader.setUInt("passCutoff", m_passToRender);
	shader.setTexture(14, m_fxaaTex);

	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_fxaaTex, 0);

	glBindVertexArray(m_emptyVAO);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glEnable(GL_DEPTH_TEST);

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
	
	pass0(camera, lightProjection, lightView, windowWidth, windowHeight);
	if (m_passToRender >= 1) pass1(camera, shadowMatrix, windowWidth ,windowHeight);
	if (m_passToRender >= 2) pass2(camera, windowWidth, windowHeight);
	if (m_passToRender >= 3) pass3(camera);
	if (m_passToRender >= 4) pass4(camera, shadowMatrix);
	if (m_passToRender >= 5) pass5();

}
