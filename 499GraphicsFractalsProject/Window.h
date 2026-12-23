#pragma once

#include <GLFW/glfw3.h>
#include <string>
#include <stdexcept>
#include <functional>
class Window
{
private:

	static constexpr int VSync = 1;
	unsigned int m_width{};
	unsigned int m_height{};
	float m_time{};
	std::string m_title{};


	std::function<void(int, int, int, int)> m_onKey{};
	std::function<void(int, int)> m_onReshape{};
	std::function<void(int, int, int, int, int)> m_onMouse;
	friend class ImGuiUi;

public:
	GLFWwindow* m_window{ nullptr };
	Window() = default;

	Window(unsigned int width, unsigned int height)
		: m_width{ width }, m_height{ height }
	{
		//glfwWindowHint(GLFW_SAMPLES, 32);
		glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
		glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
		glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

		m_window = glfwCreateWindow(width, height, "Meadow Simulator", NULL, NULL);
		if (!m_window)
		{
			glfwTerminate();
			throw std::runtime_error("glfw failed to create window!\n");
		}

		glEnable(GL_MULTISAMPLE);
		glfwSetWindowUserPointer(m_window, this);
		glfwSetKeyCallback(m_window, glfwKeyCallback);
		glfwSetMouseButtonCallback(m_window, glfwMouseCallback);
		glfwSetFramebufferSizeCallback(m_window, glfwReshapeCallback);
		glfwSetErrorCallback(glfwErrorCallback);
		glfwMakeContextCurrent(m_window);
		glfwSwapInterval(VSync);

		m_time = static_cast<float>(glfwGetTime());
	}

	~Window()
	{
		glfwTerminate();
	}

	float width()
	{
		return m_width;
	}

	float height()
	{
		return m_height;
	}

	float aspect() const
	{
		return static_cast<float>(m_width) / static_cast<float>(m_height);
	}

	//called every frame
	float deltaTime()
	{
		float curTime = glfwGetTime();
		float dTime = curTime - m_time;
		m_time = curTime;
		return dTime;
	}

	void setShouldClose(bool shouldClose)
	{
		glfwSetWindowShouldClose(m_window, shouldClose ? GLFW_TRUE : GLFW_FALSE);
	}

	static void glfwMouseCallback(GLFWwindow* glfwWindow, int button, int action, int mods)
	{
		Window* window = static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));
		if (!window) return;
		double xpos, ypos;
		glfwGetCursorPos(window->m_window, &xpos, &ypos);
		window->m_onMouse(button, action, mods, xpos, ypos);
	}

	static void glfwKeyCallback(GLFWwindow* glfwWindow, int key, int scancode, int action, int mods)
	{
		Window* window = static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));
		if (!window) return;

		window->m_onKey(key, scancode, action, mods);

	}

	static void glfwErrorCallback(int error, const char* description)
	{
		fprintf(stderr, "GLFW Error %d: %s\n", error, description);
	}


	static void glfwReshapeCallback(GLFWwindow* glfwWindow, int width, int height)
	{
		Window* window = static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));
		if (!window) return;

		window->m_width = width;
		window->m_height = height;
		window->m_onReshape(width, height);
	}

	void setReshapeCallback(std::function<void(int, int)> func)
	{
		m_onReshape = func;
	}

	void setKeyCallback(std::function<void(int, int, int, int)> func)
	{
		m_onKey = func;
	}

	void setMouseCallback(std::function<void(int, int, int, int, int)> func)
	{
		m_onMouse = func;
	}

	bool shouldClose() const
	{
		return glfwWindowShouldClose(m_window);
	}

	void makeContextCurrent()
	{
		glfwMakeContextCurrent(m_window);
	}

	void swapBuffers()
	{
		glfwSwapBuffers(m_window);
	}

	void pollEvents()
	{
		glfwPollEvents();
	}

};