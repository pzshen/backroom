// Camera.h —— 第一人称相机：鼠标视角 + WASD 水平位移（地形与碰撞由调用方处理）
#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

class Camera
{
public:
    glm::vec3 Position{0.0f, 0.0f, 0.0f};
    glm::vec3 Front{0.0f, 0.0f, -1.0f};
    glm::vec3 Up{0.0f, 1.0f, 0.0f};
    glm::vec3 Right{1.0f, 0.0f, 0.0f};
    glm::vec3 WorldUp{0.0f, 1.0f, 0.0f};

    float Yaw = -90.0f;     // 绕 Y 轴（向左为正）
    float Pitch = 0.0f;     // 俯仰，限制在 ±89°
    float MouseSensitivity = 0.10f;
    float MovementSpeed = 2.6f;   // 米/秒
    float EyeHeight = 1.62f;      // 眼睛相对脚下地面的高度
    float Fov = 68.0f;
    float NearPlane = 0.05f;
    float FarPlane = 90.0f;

    void Reset(const glm::vec3& pos, float yawDeg)
    {
        Position = pos;
        Yaw = yawDeg;
        Pitch = 0.0f;
        updateVectors();
    }

    // 鼠标位移（像素增量），不依赖窗口中心
    void processMouseMovement(float dx, float dy)
    {
        Yaw += dx * MouseSensitivity;
        Pitch -= dy * MouseSensitivity;
        Pitch = glm::clamp(Pitch, -89.0f, 89.0f);
        updateVectors();
    }

    // 返回本帧期望的水平位移向量（已按速度与 dt 缩放）
    glm::vec3 moveDelta(bool w, bool s, bool a, bool d, float dt, bool sprint) const
    {
        glm::vec3 dir(0.0f);
        glm::vec3 flatFront = glm::normalize(glm::vec3(Front.x, 0.0f, Front.z));
        glm::vec3 flatRight = glm::normalize(glm::vec3(Right.x, 0.0f, Right.z));

        if (w) dir += flatFront;
        if (s) dir -= flatFront;
        if (d) dir += flatRight;
        if (a) dir -= flatRight;
        if (glm::length(dir) > 0.0001f) dir = glm::normalize(dir);

        float speed = MovementSpeed * (sprint ? 1.75f : 1.0f);
        return dir * speed * dt;
    }

    glm::mat4 viewMatrix() const
    {
        return glm::lookAt(Position, Position + Front, Up);
    }

    glm::mat4 projectionMatrix(float aspect) const
    {
        return glm::perspective(glm::radians(Fov), aspect, NearPlane, FarPlane);
    }

    // 相机朝向的水平方向（用于小地图箭头）
    glm::vec2 heading() const
    {
        glm::vec3 f = glm::normalize(glm::vec3(Front.x, 0.0f, Front.z));
        return glm::vec2(f.x, f.z);
    }

private:
    void updateVectors()
    {
        glm::vec3 front;
        front.x = cos(glm::radians(Yaw)) * cos(glm::radians(Pitch));
        front.y = sin(glm::radians(Pitch));
        front.z = sin(glm::radians(Yaw)) * cos(glm::radians(Pitch));
        Front = glm::normalize(front);
        Right = glm::normalize(glm::cross(Front, WorldUp));
        Up = glm::normalize(glm::cross(Right, Front));
    }
};
