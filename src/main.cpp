#include <array>
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <expected>
#include <format>
#include <fstream>
#include <optional>
#include <print>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#define GL_SILENCE_DEPRECATION
#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/mat4x4.hpp>
#include <glm/gtc/type_ptr.hpp>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

class Shader {
    unsigned int ID = 0;
    Shader(unsigned int shaderID);

public:
    static std::expected<Shader, std::runtime_error> init(
        const std::string &vertexShaderPath,
        const std::string &fragmentShaderPath
    );
    void setMat4(const std::string &name, const glm::mat4 &data);
    void setMat3(const std::string &name, const glm::mat3 &data);
    void setVec3(const std::string &name, const glm::vec3 &data);
    void use();

    ~Shader();
    Shader(const Shader &) = delete;
    Shader operator=(const Shader &) = delete;
    Shader(Shader &&);
    Shader operator=(Shader &&) = delete;
};

class ShadowMap;
class Model {
    std::vector<float> vertices;
    Shader &shader;
    unsigned int VBO = 0, VAO = 0;
    glm::mat4 model = glm::identity<glm::mat4>();
    glm::vec3 color = glm::vec3(1.0, 1.0, 1.0);

public:
    Model(
        std::vector<float> &&vertices,
        Shader &shader,
        const glm::vec3 &color
    );
    void draw(
        const glm::mat4 &projection,
        const glm::mat4 &view,
        const glm::vec3 &directionalLight,
        const ShadowMap &shadowMap,
        const glm::vec3 &cameraPos
    );
    void translate(const glm::vec3 &vert);
    void scale(const glm::vec3 &scale);
    void setColor(const glm::vec3 &color);
    void resetModel();

    ~Model();
    Model(Model &&);
    Model(const Model &);
    Model operator=(const Model &) = delete;

    friend class ShadowMap;
};

class ShadowMap {
    static const int shadowWidth = 2048, shadowHeight = 2048;
    static std::optional<Shader> shader;

    unsigned int FBO;

    ShadowMap(const ShadowMap &) = delete;
    ShadowMap(ShadowMap &&) = delete;
    ShadowMap operator=(ShadowMap &&) = delete;
    ShadowMap operator=(const ShadowMap &) = delete;
    ShadowMap(
        unsigned int FBO,
        unsigned int depthMap,
        const glm::mat4 &lightProjection,
        const glm::mat4 &lightView
    );

public:
    unsigned int depthMap;
    glm::mat4 lightProjection = glm::identity<glm::mat4>();
    glm::mat4 lightView = glm::identity<glm::mat4>();

    void render(
        std::array<Model, 3> &models,
        GLFWwindow *window
    );
    const glm::mat4 &getProjection() const;
    const glm::mat4 &getView() const;

    ~ShadowMap();
    static ShadowMap generate(
        const glm::vec3 &lightPos,
        const glm::vec3 &target
    );
};

static std::array<Model, 3> initModels(Shader &shader);

static int screenWidth = 800, screenHeight = 600;
int main() {
    glfwSetErrorCallback([](int error, const char *desc){
        std::println(stderr, "Error: {}", desc);
    });

    // initialize glfw window
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);

    GLFWwindow *window = glfwCreateWindow(
        screenWidth, screenHeight,
        "Depth Buffer Look", NULL, NULL
    );
    assert(window != NULL && "Failed to initialize glfw window");
    glfwMakeContextCurrent(window);

    // initialize GLAD
    assert(
        gladLoadGLLoader((GLADloadproc) glfwGetProcAddress) &&
        "Failed to initialize glad"
    );

    glfwSetFramebufferSizeCallback(window, [](GLFWwindow *window, int width, int height){
        glViewport(0, 0, width, height);
        screenWidth = width;
        screenHeight = height;
    });

    auto shader = Shader::init(
        "assets/vertex.glsl",
        "assets/fragment.glsl"
    );
    if (!shader.has_value()) {
        std::println(stderr, "{}", shader.error().what());
        return EXIT_FAILURE;
    }

    auto directionalLight = glm::normalize(glm::vec3(-1.0, 1.0, 1.0));
    auto models = initModels(shader.value());
    auto shadowMap = ShadowMap::generate(
        directionalLight * 7.0f,
        directionalLight
    );
    auto cameraPos = glm::vec3(5.0, 3.0, 4.0);

    while (!glfwWindowShouldClose(window)) {
        glEnable(GL_DEPTH_TEST);

        shadowMap.render(models, window);
        glClearColor(0.1, 0.1, 0.1, 1.0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        for (auto& model : models) {
            model.draw(
                glm::perspective(
                    glm::radians(45.0f),
                    (float)screenWidth / (float)screenHeight,
                    1.0f, 100.0f
                ),
                glm::lookAt(
                    cameraPos,
                    glm::vec3(0.0, 0.0, 0.0),
                    glm::vec3(0.0, 1.0, 0.0)
                ),
                directionalLight,
                shadowMap,
                cameraPos
            );
        }

        assert(glGetError() == GL_NO_ERROR);

        glfwPollEvents();
        glfwSwapBuffers(window);
    }
}

Shader::Shader(unsigned int shaderID)
: ID(shaderID) {}


Shader::~Shader() {
    if (ID > 0) {
        glDeleteProgram(ID);
    }
}

Shader::Shader(Shader &&shd) {
    ID = shd.ID;
    shd.ID = 0;
}

Model::Model(std::vector<float> &&vertices, Shader &shader, const glm::vec3 &color)
    : vertices(vertices), shader(shader), color(color)
{
    // initialize and copy data to buffer
    glGenBuffers(1, &VBO);
    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(
        GL_ARRAY_BUFFER,
        this->vertices.size() * sizeof(float),
        this->vertices.data(),
        GL_STATIC_DRAW
    );

    // configure the vertex data (aPos)
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void *)0);
    glEnableVertexAttribArray(0);

    // aNormal
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void *) (3 * sizeof(float)));
    glEnableVertexAttribArray(1);
}

Model::Model(const Model &model) :
    vertices(model.vertices),
    shader(model.shader),
    color(model.color),
    model(model.model)
{
    // initialize and copy data to buffer
    glGenBuffers(1, &VBO);
    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(
        GL_ARRAY_BUFFER,
        this->vertices.size() * sizeof(float),
        this->vertices.data(),
        GL_STATIC_DRAW
    );

    // configure the vertex data (aPos)
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void *)0);
    glEnableVertexAttribArray(0);

    // aNormal
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void *) (3 * sizeof(float)));
    glEnableVertexAttribArray(1);
}

void Model::translate(const glm::vec3 &vert) {
    model = glm::translate(model, vert);
}

void Model::scale(const glm::vec3 &scale) {
    model = glm::scale(model, scale);
}

void Model::setColor(const glm::vec3 &color) {
    this->color = color;
}

void Model::resetModel() {
    model = glm::identity<glm::mat4>();
}

Model::~Model() {
    if (VBO > 0) {
        glDeleteBuffers(1, &VBO);
    }

    if (VAO > 0) {
        glDeleteVertexArrays(1, &VAO);
    }
}

Model::Model(Model &&from)
    : vertices(std::move(from.vertices)), shader(from.shader)
{
    VBO = from.VBO;
    from.VBO = 0;

    VAO = from.VAO;
    from.VAO = 0;

    model = from.model;
    color = from.color;
}

static std::array<Model, 3> initModels(Shader &shader) {
    Model floor(
        {
            -5.0, 0.0, -5.0,    0.0, 1.0, 0.0,    // lb
            -5.0, 0.0,  5.0,    0.0, 1.0, 0.0,    // lf
             5.0, 0.0,  5.0,    0.0, 1.0, 0.0,    // rf
            -5.0, 0.0, -5.0,    0.0, 1.0, 0.0,    // lb
             5.0, 0.0, -5.0,    0.0, 1.0, 0.0,    // rb
             5.0, 0.0,  5.0,    0.0, 1.0, 0.0,    // rf
        },
        shader,
        glm::vec3(1.0, 1.0, 1.0)
    );
    Model cube(
        {
            // vertices             // normals          // labels
            // front face
            -1.0,  1.0,  1.0,        0.0,  0.0,  1.0,     // ltf
            -1.0, -1.0,  1.0,        0.0,  0.0,  1.0,     // lbf
             1.0, -1.0,  1.0,        0.0,  0.0,  1.0,     // rbf
            -1.0,  1.0,  1.0,        0.0,  0.0,  1.0,     // ltf
             1.0, -1.0,  1.0,        0.0,  0.0,  1.0,     // rbf
             1.0,  1.0,  1.0,        0.0,  0.0,  1.0,     // rtf

            // top face
            -1.0,  1.0,  1.0,        0.0,  1.0,  0.0,     // ltf
             1.0,  1.0,  1.0,        0.0,  1.0,  0.0,     // rtf
            -1.0,  1.0, -1.0,        0.0,  1.0,  0.0,     // ltb
             1.0,  1.0,  1.0,        0.0,  1.0,  0.0,     // rtf
            -1.0,  1.0, -1.0,        0.0,  1.0,  0.0,     // ltb
             1.0,  1.0, -1.0,        0.0,  1.0,  0.0,     // rtb

            // back face
            -1.0,  1.0, -1.0,        0.0,  0.0, -1.0,     // ltb
            -1.0, -1.0, -1.0,        0.0,  0.0, -1.0,     // lbb
             1.0, -1.0, -1.0,        0.0,  0.0, -1.0,     // rbb
            -1.0,  1.0, -1.0,        0.0,  0.0, -1.0,     // ltb
             1.0, -1.0, -1.0,        0.0,  0.0, -1.0,     // rbb
             1.0,  1.0, -1.0,        0.0,  0.0, -1.0,     // rtb

            // bottom face
            -1.0, -1.0,  1.0,        0.0, -1.0,  0.0,     // lbf
             1.0, -1.0,  1.0,        0.0, -1.0,  0.0,     // rbf
            -1.0, -1.0, -1.0,        0.0, -1.0,  0.0,     // lbb
             1.0, -1.0,  1.0,        0.0, -1.0,  0.0,     // rbf
            -1.0, -1.0, -1.0,        0.0, -1.0,  0.0,     // lbb
             1.0, -1.0, -1.0,        0.0, -1.0,  0.0,     // rbb

            // left face
            -1.0,  1.0,  1.0,       -1.0,  0.0,  0.0,     // ltf
            -1.0, -1.0,  1.0,       -1.0,  0.0,  0.0,     // lbf
            -1.0, -1.0, -1.0,       -1.0,  0.0,  0.0,     // lbb
            -1.0, -1.0, -1.0,       -1.0,  0.0,  0.0,     // lbb
            -1.0,  1.0,  1.0,       -1.0,  0.0,  0.0,     // ltf
            -1.0,  1.0, -1.0,       -1.0,  0.0,  0.0,     // ltb

            // right face
             1.0,  1.0,  1.0,        1.0,  0.0,  0.0,     // rtf
             1.0, -1.0,  1.0,        1.0,  0.0,  0.0,     // rbf
             1.0, -1.0, -1.0,        1.0,  0.0,  0.0,     // rbb
             1.0, -1.0, -1.0,        1.0,  0.0,  0.0,     // rbb
             1.0,  1.0,  1.0,        1.0,  0.0,  0.0,     // rtf
             1.0,  1.0, -1.0,        1.0,  0.0,  0.0,     // rtb,
        },
        shader,
        glm::vec3(0.1, 0.2, 0.5)
    );
    cube.translate(glm::vec3(0.0, 0.5, 0.0));
    cube.scale(glm::vec3(0.5, 0.5, 0.5));

    Model cube2(cube);
    cube2.setColor(glm::vec3(0.2, 0.5, 0.0));
    cube2.resetModel();
    cube2.scale(glm::vec3(0.25, 0.25, 0.25));
    cube2.translate(glm::vec3(-0.5, 5.0, 3.5));

    return {
        std::move(floor),
        std::move(cube),
        std::move(cube2)
    };
}

std::string getSource(const std::string &fileLocation) {
    std::ifstream inputFile(fileLocation);
    std::stringstream buffer;
    buffer << inputFile.rdbuf();
    return buffer.str();
}

std::expected<Shader, std::runtime_error> Shader::init(
    const std::string &vertexShaderPath,
    const std::string &fragmentShaderPath
) {
    int success;
    char infoLog[512];

    const auto vertexShaderCode = getSource(vertexShaderPath);
    const char *vertexShaderSource = vertexShaderCode.c_str();
    unsigned int vertexShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertexShader, 1, &vertexShaderSource, NULL);
    glCompileShader(vertexShader);

    glGetShaderiv(vertexShader, GL_COMPILE_STATUS, &success);
    if (!success) {
        glGetShaderInfoLog(vertexShader, 512, NULL, infoLog);
        return std::unexpected<std::runtime_error>(std::format(
            "ERROR :: VERTEX SHADER :: {}", infoLog));
    }

    const auto fragmentShaderCode = getSource(fragmentShaderPath);
    const char *fragmentShaderSource = fragmentShaderCode.c_str();
    unsigned int fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragmentShader, 1, &fragmentShaderSource, NULL);
    glCompileShader(fragmentShader);

    glGetShaderiv(fragmentShader, GL_COMPILE_STATUS, &success);
    if (!success) {
        glDeleteShader(vertexShader);
        glGetShaderInfoLog(fragmentShader, 512, NULL, infoLog);
        return std::unexpected<std::runtime_error>(std::format(
            "ERROR :: FRAGMENT SHADER :: {}", infoLog));
    }

    unsigned int shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram, vertexShader);
    glAttachShader(shaderProgram, fragmentShader); 
    glLinkProgram(shaderProgram);

    glGetProgramiv(shaderProgram, GL_LINK_STATUS, &success);
    if (!success) {
        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);
        glGetProgramInfoLog(shaderProgram, 512, NULL, infoLog);
        return std::unexpected<std::runtime_error>(std::format(
            "ERROR :: PROGRAM LINKING :: {}", infoLog));
    }

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    return Shader(shaderProgram);
}

void Shader::setMat4(const std::string &name, const glm::mat4 &data) {
    glUniformMatrix4fv(
        glGetUniformLocation(ID, name.c_str()),
        1, GL_FALSE,
        glm::value_ptr(data)
    );
}

void Shader::setMat3(const std::string &name, const glm::mat3 &data) {
    glUniformMatrix3fv(
        glGetUniformLocation(ID, name.c_str()),
        1, GL_FALSE,
        glm::value_ptr(data)
    );
}

void Shader::setVec3(const std::string &name, const glm::vec3 &data) {
    glUniform3f(
        glGetUniformLocation(ID, name.c_str()),
        data.x, data.y, data.z
    );
}

void Shader::use() {
    glUseProgram(ID);
}

void Model::draw(
    const glm::mat4 &projection,
    const glm::mat4 &view,
    const glm::vec3 &directionalLight,
    const ShadowMap &shadowMap,
    const glm::vec3 &cameraPos
) {
    shader.use();
    shader.setMat4("projection", projection);
    shader.setMat4("view", view);
    shader.setMat4("model", model);
    shader.setMat3("model_normal", glm::transpose(glm::inverse(model)));
    shader.setVec3("directionalLight", directionalLight);
    shader.setVec3("lightColor", glm::vec3(1.0, 1.0, 1.0));
    shader.setVec3("aColor", color);
    
    // shadow stuff
    shader.setMat4("lightProjection", shadowMap.lightProjection);
    shader.setMat4("lightView", shadowMap.lightView);
    shader.setVec3("viewPos", cameraPos);
    glBindTexture(GL_TEXTURE_2D, shadowMap.depthMap);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);

    glDrawArrays(GL_TRIANGLES, 0, vertices.size()/6);
}

ShadowMap::~ShadowMap() {
    glDeleteTextures(1, &depthMap);
    glDeleteFramebuffers(1, &FBO);
}

ShadowMap::ShadowMap(
    unsigned int FBO,
    unsigned int depthMap,
    const glm::mat4 &lightProjection,
    const glm::mat4 &lightView
)
    : FBO(FBO), depthMap(depthMap),
      lightProjection(lightProjection),
      lightView(lightView)
{
    if (!shader.has_value()) {
        auto shadowShader = Shader::init(
            "assets/shadow_map/vertex.glsl",
            "assets/shadow_map/fragment.glsl"
        );

        if (!shadowShader.has_value()) {
            std::println(stderr, "{}", shadowShader.error().what());
            exit(EXIT_FAILURE);
        }

        shader.emplace(std::move(
            shadowShader.value()
        ));
    }
}

std::optional<Shader> ShadowMap::shader;

ShadowMap ShadowMap::generate(
    const glm::vec3 &lightPos,
    const glm::vec3 &target
) {
    unsigned int FBO;
    glGenFramebuffers(1, &FBO);

    unsigned int depthMap;
    glGenTextures(1, &depthMap);
    glBindTexture(GL_TEXTURE_2D, depthMap);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT,
        shadowWidth, shadowHeight, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    glBindFramebuffer(GL_FRAMEBUFFER, FBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
        GL_TEXTURE_2D, depthMap, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    auto lightProjection = glm::ortho(-10.0f, 10.0f, -10.0f, 10.0f, 1.0f, 20.0f);
    auto lightView = glm::lookAt(lightPos, target, glm::vec3(0.0, 1.0, 0.0));

    return ShadowMap(
        FBO, depthMap,
        lightProjection,
        lightView
    );
}

void ShadowMap::render(
    std::array<Model, 3> &models,
    GLFWwindow *window
) {
    glViewport(0, 0, shadowWidth, shadowHeight);
    glBindFramebuffer(GL_FRAMEBUFFER, FBO);
        glClear(GL_DEPTH_BUFFER_BIT);

        // configure shader
        shader->use();
        shader->setMat4("lightProjection", lightProjection);
        shader->setMat4("lightView", lightView);

        // render scene
        for (auto &model : models) {
            shader->setMat4("model", model.model);
            glBindVertexArray(model.VAO);
            glBindBuffer(GL_ARRAY_BUFFER, model.VBO);
            glDrawArrays(GL_TRIANGLES, 0, model.vertices.size()/6);
        }

        // save depth buffer to image
        // std::vector<float> depthData(shadowWidth * shadowHeight);
        // // glReadPixels(0, 0, shadowWidth, shadowHeight, GL_DEPTH_COMPONENT, GL_FLOAT, depthData.data());
        // glBindTexture(GL_TEXTURE_2D, depthMap);
        // glGetTexImage(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, GL_FLOAT, depthData.data());
        // std::vector<unsigned char> imagePixels(shadowWidth * shadowHeight);
        // for (int i = 0; i < shadowWidth * shadowHeight; i++) {
        //     imagePixels[i] = static_cast<unsigned int>(depthData[i] * 255.0f);
        // }
        // stbi_flip_vertically_on_write(true);
        // stbi_write_png("depth.png", shadowWidth, shadowHeight, 1, imagePixels.data(), shadowWidth);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    glViewport(0, 0, width, height);
}

const glm::mat4 &ShadowMap::getProjection() const {
    return lightProjection;
}

const glm::mat4 &ShadowMap::getView() const {
    return lightView;
}
