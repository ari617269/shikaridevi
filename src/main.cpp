#include "glad/glad.h"
#include "stbef/stb_easy_font.h"
#include <GLFW/glfw3.h>
#include <vector>
#include <iostream>
#include "Object.cpp"

enum class Event { None, W, A, S, D };
Color red{1,0,0,1}, green{0,1,0,1}, white{1,1,1,1};
CustomObject obj0Shape("./data/obj0.shape");
CustomObject obj1Shape("./data/obj1.shape");
CustomObject obj2Shape("./data/obj2.shape");
CustomObject obj3Shape("./data/obj3.shape");
CustomObject obj4Shape("./data/obj4.shape");

class Window {
  public:
    Window(int w, int h, const char* title) : width(w), height(h) {
        if (!glfwInit()) throw std::runtime_error("Failed to initialize GLFW");
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        window = glfwCreateWindow(width, height, title, nullptr, nullptr);
        if (!window) {
            glfwTerminate();
            throw std::runtime_error("Failed to create GLFW window");
        }
        glfwMakeContextCurrent(window);
        if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) 
            throw std::runtime_error("Failed to initialize GLAD");
        glfwSetKeyCallback(window, key_callback);
    }
    ~Window() {
        glfwDestroyWindow(window);
        glfwTerminate();
    }
    bool shouldClose() const { return glfwWindowShouldClose(window); }
    void pollEvents() const { glfwPollEvents(); }
    void swapBuffers() const { glfwSwapBuffers(window); }
    int getWidth() const { return width; }
    int getHeight() const { return height; }
    static void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods) {
      if (action == GLFW_PRESS) {
        switch (key) {
            case GLFW_KEY_UP:
            case GLFW_KEY_W:    
            event = Event::W; break;
            case GLFW_KEY_DOWN:
            case GLFW_KEY_S:
              event = Event::S; break;
            case GLFW_KEY_LEFT:
            case GLFW_KEY_A:
              event = Event::A; break;
            case GLFW_KEY_RIGHT:
            case GLFW_KEY_D:
             event = Event::D; break;
            default:             event = Event::None; break;
        }
    }
    }
    static Event lastEvent() {
      return event;
    }

  private:
    GLFWwindow* window;
    int width, height;
    static Event event;
};
Event Window::event = Event::None;

class Shader {
  public:
    Shader(const char* vertexSrc, const char* fragmentSrc) {
        GLuint vShader = compileShader(GL_VERTEX_SHADER, vertexSrc);
        GLuint fShader = compileShader(GL_FRAGMENT_SHADER, fragmentSrc);
        programID = glCreateProgram();
        glAttachShader(programID, vShader);
        glAttachShader(programID, fShader);
        glLinkProgram(programID);
        GLint success;
        glGetProgramiv(programID, GL_LINK_STATUS, &success);
        if (!success) {
            char infoLog[512];
            glGetProgramInfoLog(programID, 512, nullptr, infoLog);
            std::cerr << "ERROR: Shader program linking failed\n" << infoLog << std::endl;
        }
        glDeleteShader(vShader);
        glDeleteShader(fShader);
    }

    ~Shader() { glDeleteProgram(programID); }
    void use() const { glUseProgram(programID); }
    void setUniform2f(const char* name, float x, float y) const {
        GLint loc = glGetUniformLocation(programID, name);
        glUniform2f(loc, x, y);
    }

  private:
    GLuint programID;
    GLuint compileShader(GLenum type, const char* source) {
        GLuint shader = glCreateShader(type);
        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);
        GLint success;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
        if (!success) {
            char infoLog[512];
            glGetShaderInfoLog(shader, 512, nullptr, infoLog);
            std::cerr << "ERROR: Shader compilation failed\n" << infoLog << std::endl;
        }
        return shader;
    }
};

class Shape {
  public:
    virtual std::vector<Vertex> getVertices() const = 0;
    virtual ~Shape() = default;
};

class Rectangle : public Shape {
  public:
    Rectangle(float x, float y, float w, float h, Color c)
        : x(x), y(y), width(w), height(h), color(c) {}
    std::vector<Vertex> getVertices() const override {
      return {
          {x, y, color}, {x+width, y, color}, {x+width, y+height, color},
          {x, y, color}, {x+width, y+height, color}, {x, y+height, color}
      };
    }
    virtual ~Rectangle() = default;

  private:
    float x, y, width, height;
    Color color;
};

class CustomShape : public Shape {
  public:
    CustomShape(CustomObject obj) : obj(obj) {}
    std::vector<Vertex> getVertices() const override {
      return obj.data;
    }
    virtual ~CustomShape() = default;
  private:
    CustomObject obj;
};

class Text : public Shape {
  public:
    Text(float x, float y, const std::string& t, Color c)
        : x(x), y(y), text(t), color(c) {}
    std::vector<Vertex> getVertices() const override {
        char buffer[99999];
        int num_quads = stb_easy_font_print(x, y, (char*)text.c_str(), nullptr, buffer, sizeof(buffer));
        std::vector<Vertex> vertices;
        float* v = (float*)buffer;
        for (int i = 0; i < num_quads; i++) {
            float x0=v[0], y0=v[1], x1=v[4], y1=v[5], x2=v[8], y2=v[9], x3=v[12], y3=v[13];
            vertices.push_back({x0,y0,color});
            vertices.push_back({x1,y1,color});
            vertices.push_back({x2,y2,color});
            vertices.push_back({x0,y0,color});
            vertices.push_back({x2,y2,color});
            vertices.push_back({x3,y3,color});
            v += 16;
        }
        return vertices;
    }

  private:
    float x, y;
    std::string text;
    Color color;
};

class Mesh {
  public:
    Mesh(const std::vector<Shape*> shapes) {
        std::vector<Vertex> vertices;
        for (auto s : shapes) {
            auto v = s->getVertices();
            vertices.insert(vertices.end(), v.begin(), v.end());
        }
        vertexCount = vertices.size();
        std::vector<float> data;
        for (const auto& v : vertices) {
            data.push_back(v.x);
            data.push_back(v.y);
            data.push_back(v.color.r);
            data.push_back(v.color.g);
            data.push_back(v.color.b);
            data.push_back(v.color.a);
        }

        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, data.size()*sizeof(float), data.data(), GL_DYNAMIC_DRAW);

        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 6*sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 6*sizeof(float), (void*)(2*sizeof(float)));
        glEnableVertexAttribArray(1);
    }

    void update(const std::vector<Shape*> shapes) {
        std::vector<Vertex> vertices;
        for (auto s : shapes) {
            auto v = s->getVertices();
            vertices.insert(vertices.end(), v.begin(), v.end());
        }
        vertexCount = vertices.size();
        std::vector<float> data;
        for (const auto& v : vertices) {
            data.push_back(v.x);
            data.push_back(v.y);
            data.push_back(v.color.r);
            data.push_back(v.color.g);
            data.push_back(v.color.b);
            data.push_back(v.color.a);
        }
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, data.size()*sizeof(float), data.data(), GL_DYNAMIC_DRAW);
    }

    void draw() const {
        glBindVertexArray(VAO);
        glDrawArrays(GL_TRIANGLES, 0, vertexCount);
    }

  private:
    GLuint VAO, VBO;
    int vertexCount;
};

class Level {
  public:
    Level(std::string fps, Event e) {
      int dx = 0, dy = 0;
      CustomObject* shape = nullptr;
      if (e == Event::A) {
        dx = -10;
        shape = &obj1Shape;
      } else if (e == Event::D) {
        dx = 10;
        shape = &obj2Shape;
      } else if (e == Event::S) {
        dy = 10;
        shape = &obj3Shape;
      } else if (e == Event::W) {
        dy = -10;
        shape = &obj4Shape;
      } else {
        shape = &obj0Shape;
      }
      
      shapes.push_back(new Rectangle(100 + dx,200 + dy,200,150,red));
      shapes.push_back(new Rectangle(400 + dx,300 + dy,150,200,green));
      shapes.push_back(new CustomShape(*shape));
      shapes.push_back(new Text(10,10,fps,white));
    }
    ~Level() {
      for (auto s : shapes) delete s;
    }
    std::vector<Shape*> shapes;
};

class FPS {
  public:
    FPS() {
      previousTime = glfwGetTime();
    }
    void frame() {
      double currentTime = glfwGetTime();
      frameCount++;
      if (currentTime - previousTime >= 1.0) {
        fps = double(frameCount)/(currentTime-previousTime);
        frameCount=0;
        previousTime = currentTime;
      }
    }
    std::string& fpsString() {
      fpsTxt = std::to_string(static_cast<int>(fps));
      return fpsTxt;
    }
  private:
    double previousTime;
    int frameCount;
    double fps = 0;
    std::string fpsTxt = std::to_string(static_cast<int>(0));;
};

class Loop {
  public:
    Loop(Window& window, Shader& shader, Mesh& mesh) {
      FPS measure;
      while (!window.shouldClose()) {
        glClear(GL_COLOR_BUFFER_BIT);
        Level level(measure.fpsString(), Window::lastEvent());
        mesh.update(level.shapes);
        shader.use();
        mesh.draw();
        window.swapBuffers();
        window.pollEvents();
        measure.frame();
      }
    }
};


int main() {
  Window window(800, 600, "2D Shapes");
  Shader shader(R"glsl(
        #version 330 core
        layout(location=0) in vec2 aPos;
        layout(location=1) in vec4 aColor;
        uniform vec2 uWindowSize;
        out vec4 vertexColor;
        void main() {
            vec2 ndc;
            ndc.x = aPos.x / uWindowSize.x * 2.0 - 1.0;
            ndc.y = 1.0 - (aPos.y / uWindowSize.y * 2.0);
            gl_Position = vec4(ndc,0,1);
            vertexColor = aColor;
        }
    )glsl", R"glsl(
        #version 330 core
        in vec4 vertexColor;
        out vec4 FragColor;
        void main() { FragColor = vertexColor; }
    )glsl");
  shader.use();
  shader.setUniform2f("uWindowSize", (float)window.getWidth(), (float)window.getHeight());
  Mesh mesh({});
  Loop loop(window, shader, mesh);
  return 0;
}