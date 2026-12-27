#include "renderer.h"

#include <glad/glad.h>

#include <algorithm>
#include <stdexcept>
#include <string>

namespace mote {

namespace {

// A quad from four vertices with no buffer: the vertex's index gives the corner.
constexpr const char *vertex_source = R"(#version 330 core
out vec2 uv;
void main()
{
    vec2 corner = vec2(gl_VertexID & 1, gl_VertexID >> 1);
    uv = vec2(corner.x, 1.0 - corner.y); // the texture's first row is the world's top
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
}
)";

constexpr const char *fragment_source = R"(#version 330 core
in vec2 uv;
out vec4 colour;
uniform sampler2D world;
void main()
{
    colour = texture(world, uv);
}
)";

unsigned compile(GLenum type, const char *source)
{
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024] = { };
        glGetShaderInfoLog(shader, sizeof log, nullptr, log);
        glDeleteShader(shader);
        throw std::runtime_error(std::string("the world's shader didn't compile: ") + log);
    }
    return shader;
}

} // namespace

WorldRenderer::WorldRenderer(int width, int height) : m_width(width), m_height(height)
{
    glGenTextures(1, &m_texture);
    glBindTexture(GL_TEXTURE_2D, m_texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);

    glGenVertexArrays(1, &m_vao);

    const unsigned vertex = compile(GL_VERTEX_SHADER, vertex_source);
    const unsigned fragment = compile(GL_FRAGMENT_SHADER, fragment_source);
    m_program = glCreateProgram();
    glAttachShader(m_program, vertex);
    glAttachShader(m_program, fragment);
    glLinkProgram(m_program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint ok = 0;
    glGetProgramiv(m_program, GL_LINK_STATUS, &ok);
    if (!ok)
        throw std::runtime_error("the world's shader didn't link");
}

WorldRenderer::~WorldRenderer()
{
    glDeleteProgram(m_program);
    glDeleteVertexArrays(1, &m_vao);
    glDeleteTextures(1, &m_texture);
}

WorldView WorldRenderer::layout(int pixels_wide, int pixels_high) const noexcept
{
    WorldView view;
    view.scale = std::max(1, std::min(pixels_wide / m_width, pixels_high / m_height));
    view.x = (pixels_wide - m_width * view.scale) / 2;
    view.y = (pixels_high - m_height * view.scale) / 2;
    return view;
}

void WorldRenderer::draw(std::span<const std::uint32_t> rgba, int pixels_wide, int pixels_high)
{
    glBindTexture(GL_TEXTURE_2D, m_texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, m_width, m_height, GL_RGBA, GL_UNSIGNED_BYTE,
                    rgba.data());

    const WorldView view = layout(pixels_wide, pixels_high);
    // GL's viewport counts from the bottom.
    glViewport(view.x, pixels_high - view.y - m_height * view.scale, m_width * view.scale,
               m_height * view.scale);
    glUseProgram(m_program);
    glActiveTexture(GL_TEXTURE0);
    glUniform1i(glGetUniformLocation(m_program, "world"), 0);
    glBindVertexArray(m_vao);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);
    glUseProgram(0);
}

} // namespace mote
