#include "glad/glad.h"
#include "stbef/stb_easy_font.h"
#include <GLFW/glfw3.h>
#include <vector>
#include <iostream>

const char* vertexShaderSource = R"glsl(
#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aColor;
uniform vec2 uWindowSize;
out vec4 vertexColor;
void main() {
  vec2 ndc;
  ndc.x = aPos.x / uWindowSize.x * 2.0 - 1.0;
  ndc.y = 1.0 - (aPos.y / uWindowSize.y * 2.0);

  // vec2 ndc = (aPos / uWindowSize) * 2.0 - 1.0;
  // ndc.y = 1.0 - ndc.y;
  gl_Position = vec4(ndc, 0.0, 1.0);
  vertexColor = aColor;
}
)glsl";
const char* fragmentShaderSource = R"glsl(
#version 330 core
in vec4 vertexColor;
out vec4 FragColor;
void main() {
  FragColor = vertexColor;
}
)glsl";


struct Color { float r, g, b, a; };
struct Vertex { float x, y; Color color; };
struct Shape { std::vector<Vertex> vertices; };
Color red = {1.0f, 0.0f, 0.0f, 1.0f};
Color green = {0.0f, 1.0f, 0.0f, 1.0f};
Color white = {1.0f, 1.0f, 1.0f, 1.0f};

Vertex pixelToShader(float px, float py, Color color) {
  Vertex v;
  v.x = px;
  v.y = py;
  v.color = color;
  return v;
}
Shape createRectangle(float x, float y, float width, float height, Color color) {
  Shape rect;
  rect.vertices.push_back(pixelToShader(x, y, color));
  rect.vertices.push_back(pixelToShader(x + width, y, color));
  rect.vertices.push_back(pixelToShader(x + width, y + height, color));
  rect.vertices.push_back(pixelToShader(x, y, color));
  rect.vertices.push_back(pixelToShader(x + width, y + height, color));
  rect.vertices.push_back(pixelToShader(x, y + height, color));
  return rect;
}
std::vector<float> buildVertexData(const std::vector<Shape>& shapes) {
  std::vector<float> data;
  for (const Shape & shape : shapes) {
    for (const Vertex& v : shape.vertices) {
      data.push_back(v.x);
      data.push_back(v.y);
      data.push_back(v.color.r);
      data.push_back(v.color.g);
      data.push_back(v.color.b);
      data.push_back(v.color.a);
    }
  }
  return data;
}

void setupBuffers(GLuint &VAO, GLuint &VBO, const std::vector<float>& vertexData) {
  glGenVertexArrays(1, &VAO);
  glGenBuffers(1, &VBO);
  glBindVertexArray(VAO);
  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  glBufferData(GL_ARRAY_BUFFER, vertexData.size() * sizeof(float), vertexData.data(), GL_DYNAMIC_DRAW);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(2 * sizeof(float)));
  glEnableVertexAttribArray(1);
}
void updateVertexBuffer(GLuint VBO, const std::vector<float>& vertexData) {
  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  glBufferSubData(GL_ARRAY_BUFFER, 0, vertexData.size() * sizeof(float), vertexData.data());
}
void drawShapes(GLuint VAO, int vertexCount) {
  glBindVertexArray(VAO);
  glDrawArrays(GL_TRIANGLES, 0, vertexCount);
}

GLFWwindow* initGLFW(int width, int height, const char* title) {
  if (!glfwInit()) {
    std::cerr << "Failed to initialize GLFW\n";
    return nullptr;
  }
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
  GLFWwindow* window = glfwCreateWindow(width, height, title, nullptr, nullptr);
  if (!window) {
    std::cerr << "Failed to create GLFW window\n";
    glfwTerminate();
    return nullptr;
  }
  glfwMakeContextCurrent(window);
  return window;
}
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
GLuint createShaderProgram(const char* vertexSrc, const char* fragmentSrc) {
  GLuint vertexShader = compileShader(GL_VERTEX_SHADER, vertexSrc);
  GLuint fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentSrc);
  GLuint program = glCreateProgram();
  glAttachShader(program, vertexShader);
  glAttachShader(program, fragmentShader);
  glLinkProgram(program);
  GLint success;
  glGetProgramiv(program, GL_LINK_STATUS, &success);
  if (!success) {
    char infoLog[512];
    glGetProgramInfoLog(program, 512, nullptr, infoLog);
    std::cerr << "ERROR: Program linking failed\n" << infoLog << std::endl;
  }
  glDeleteShader(vertexShader);
  glDeleteShader(fragmentShader);
  return program;
}


std::vector<Shape> getShapes() {
  std::vector<Shape> shapes;
  shapes.push_back(createRectangle(100, 100, 200, 150, red));
  shapes.push_back(createRectangle(400, 300, 150, 200, green));
  return shapes;
}

Shape createText(float x, float y, const char* text, Color color) {
char buffer[99999];
int num_quads = stb_easy_font_print(x, y, (char*)text, nullptr, buffer, sizeof(buffer));
Shape s;
float* v = (float*)buffer;
for (int i = 0; i < num_quads; i++) {
    float x0 = v[0], y0 = v[1];
    float x1 = v[4], y1 = v[5];
    float x2 = v[8], y2 = v[9];
    float x3 = v[12], y3 = v[13];

    s.vertices.push_back(pixelToShader(x0, y0, color));
    s.vertices.push_back(pixelToShader(x1, y1, color));
    s.vertices.push_back(pixelToShader(x2, y2, color));

    s.vertices.push_back(pixelToShader(x0, y0, color));
    s.vertices.push_back(pixelToShader(x2, y2, color));
    s.vertices.push_back(pixelToShader(x3, y3, color));

    v += 16; // move to next quad (4 vertices * 4 floats)
}
return s;
}



int main() {
  int windowWidth = 800, windowHeight = 600;
  GLFWwindow* window = initGLFW(windowWidth, windowHeight, "2D Shapes");
  if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
    std::cerr << "Failed to initialize GLAD\n";
    return -1;
  }
  if (!window) return -1;

  
std::vector<Shape> shapes = getShapes();
    shapes.push_back(createText(10, 10, "0 1 2 3 4", white));
  std::vector<float> vertexData = buildVertexData(shapes);

  GLuint VAO, VBO;
  setupBuffers(VAO, VBO, vertexData);
  GLuint shaderProgram = createShaderProgram(vertexShaderSource, fragmentShaderSource);
  glUseProgram(shaderProgram);
  GLuint uWindowSizeLoc = glGetUniformLocation(shaderProgram, "uWindowSize");
  glUniform2f(uWindowSizeLoc, (float)windowWidth, (float)windowHeight);


  double previousTime = glfwGetTime();
  int frameCount = 0;
  double frames = 0;

  // Step 5 & 6: Render loop
  while (!glfwWindowShouldClose(window)) {
    glClear(GL_COLOR_BUFFER_BIT);

    // If shapes change, update vertex data:
    std::vector<Shape> shapes = getShapes();
    char fpsText[32];
    snprintf(fpsText, 10, "%f", frames);
    shapes.push_back(createText(10, 10, (char *)fpsText, white));
    vertexData = buildVertexData(shapes);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, vertexData.size() * sizeof(float), vertexData.data(), GL_DYNAMIC_DRAW);


    glUseProgram(shaderProgram);
    // If window size changes dynamically:
    // glUniform2f(uWindowSizeLoc, (float)windowWidth, (float)windowHeight);
    drawShapes(VAO, vertexData.size() / 6);
    glfwSwapBuffers(window);
    glfwPollEvents();

    double currentTime = glfwGetTime();
    frameCount++;
    if (currentTime - previousTime >= 1.0) {
      frames = double(frameCount) / (currentTime - previousTime);
      frameCount = 0;
      previousTime = currentTime;
    }
  }

  glfwDestroyWindow(window);
  glfwTerminate();
  return 0;
}