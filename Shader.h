// Shader.h —— 极简着色器封装：从磁盘读取 .vert/.frag，编译、链接、设置 uniform
#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <iostream>

class Shader
{
public:
    unsigned int ID = 0;

    Shader() = default;

    // 从文件加载并在运行时编译链接
    Shader(const char* vertPath, const char* fragPath)
    {
        loadFromFile(vertPath, fragPath);
    }

    void loadFromFile(const char* vertPath, const char* fragPath)
    {
        std::string vsCode = readFile(vertPath);
        std::string fsCode = readFile(fragPath);
        if (vsCode.empty()) std::cerr << "[Shader] 顶点着色器为空或读取失败: " << vertPath << std::endl;
        if (fsCode.empty()) std::cerr << "[Shader] 片元着色器为空或读取失败: " << fragPath << std::endl;

        unsigned int vs = compileStage(GL_VERTEX_SHADER, vsCode, vertPath);
        unsigned int fs = compileStage(GL_FRAGMENT_SHADER, fsCode, fragPath);

        if (ID) glDeleteProgram(ID);
        ID = glCreateProgram();
        glAttachShader(ID, vs);
        glAttachShader(ID, fs);
        glLinkProgram(ID);

        int ok = 0;
        glGetProgramiv(ID, GL_LINK_STATUS, &ok);
        if (!ok)
        {
            char log[1024];
            glGetProgramInfoLog(ID, 1024, nullptr, log);
            std::cerr << "[Shader] 链接失败:\n" << log << std::endl;
        }
        glDeleteShader(vs);
        glDeleteShader(fs);
    }

    void use() const { glUseProgram(ID); }

    void setBool(const std::string& name, bool v) const { glUniform1i(loc(name), (int)v); }
    void setInt(const std::string& name, int v) const { glUniform1i(loc(name), v); }
    void setFloat(const std::string& name, float v) const { glUniform1f(loc(name), v); }
    void setVec2(const std::string& name, const glm::vec2& v) const { glUniform2fv(loc(name), 1, glm::value_ptr(v)); }
    void setVec3(const std::string& name, const glm::vec3& v) const { glUniform3fv(loc(name), 1, glm::value_ptr(v)); }
    void setVec4(const std::string& name, const glm::vec4& v) const { glUniform4fv(loc(name), 1, glm::value_ptr(v)); }
    void setMat4(const std::string& name, const glm::mat4& m) const
    {
        glUniformMatrix4fv(loc(name), 1, GL_FALSE, glm::value_ptr(m));
    }

private:
    int loc(const std::string& name) const
    {
        // 查询失败时返回 -1，glUniform* 对 -1 是安全的空操作
        return glGetUniformLocation(ID, name.c_str());
    }

    static std::string readFile(const char* path)
    {
        std::ifstream f(path, std::ios::in | std::ios::binary);
        if (!f.is_open()) return std::string();
        std::stringstream ss;
        ss << f.rdbuf();
        return ss.str();
    }

    static unsigned int compileStage(GLenum type, const std::string& src, const char* path)
    {
        unsigned int sh = glCreateShader(type);
        const char* c = src.c_str();
        glShaderSource(sh, 1, &c, nullptr);
        glCompileShader(sh);

        int ok = 0;
        glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
        if (!ok)
        {
            char log[1024];
            glGetShaderInfoLog(sh, 1024, nullptr, log);
            std::cerr << "[Shader] 编译失败 (" << path << "):\n" << log << std::endl;
        }
        return sh;
    }
};
