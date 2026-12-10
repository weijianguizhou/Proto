#pragma once

#include <array>
#include <cmath>

namespace proto {

struct Vec3 {
    double x{0.0};
    double y{0.0};
    double z{0.0};

    Vec3() = default;
    Vec3(double x_, double y_, double z_) : x(x_), y(y_), z(z_) {}
};

// Hamilton convention, scalar part first: (w, x, y, z).
struct Quat {
    double w{1.0};
    double x{0.0};
    double y{0.0};
    double z{0.0};

    Quat() = default;
    Quat(double w_, double x_, double y_, double z_) : w(w_), x(x_), y(y_), z(z_) {}
};

inline Quat operator*(const Quat& a, const Quat& b) {
    return Quat{
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
    };
}

inline Quat conjugate(const Quat& q) { return Quat{q.w, -q.x, -q.y, -q.z}; }

inline Quat normalize(const Quat& q) {
    const double n = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    if (n < 1e-12) {
        return Quat{};
    }
    return Quat{q.w / n, q.x / n, q.y / n, q.z / n};
}

// URDF fixed-axis roll/pitch/yaw: R = Rz(yaw) * Ry(pitch) * Rx(roll).
inline Quat quatFromRPY(double roll, double pitch, double yaw) {
    const double cr = std::cos(roll * 0.5);
    const double sr = std::sin(roll * 0.5);
    const double cp = std::cos(pitch * 0.5);
    const double sp = std::sin(pitch * 0.5);
    const double cy = std::cos(yaw * 0.5);
    const double sy = std::sin(yaw * 0.5);

    const Quat qx{cr, sr, 0.0, 0.0};
    const Quat qy{cp, 0.0, sp, 0.0};
    const Quat qz{cy, 0.0, 0.0, sy};
    return qz * qy * qx;
}

struct Transform {
    Vec3 translation;
    Quat rotation;

    Transform() = default;
    Transform(const Vec3& t, const Quat& q) : translation(t), rotation(normalize(q)) {}

    static Transform fromXYZRPY(const Vec3& xyz, const Vec3& rpy) {
        return Transform{xyz, quatFromRPY(rpy.x, rpy.y, rpy.z)};
    }

    Vec3 rotate(const Vec3& v) const {
        const Quat p{0.0, v.x, v.y, v.z};
        const Quat r = rotation * p * conjugate(rotation);
        return Vec3{r.x, r.y, r.z};
    }

    // Compose: (this * other) applies `other` first, then `this`.
    Transform operator*(const Transform& other) const {
        const Vec3 rotated = rotate(other.translation);
        return Transform{
            Vec3{translation.x + rotated.x, translation.y + rotated.y, translation.z + rotated.z},
            rotation * other.rotation,
        };
    }

    // Row-major 4x4 matrix. `scale` is applied in the local frame (R * S).
    std::array<double, 16> toMatrix(const Vec3& scale = Vec3{1.0, 1.0, 1.0}) const {
        const Quat& q = rotation;
        const double xx = q.x * q.x;
        const double yy = q.y * q.y;
        const double zz = q.z * q.z;
        const double xy = q.x * q.y;
        const double xz = q.x * q.z;
        const double yz = q.y * q.z;
        const double wx = q.w * q.x;
        const double wy = q.w * q.y;
        const double wz = q.w * q.z;

        const double r00 = 1.0 - 2.0 * (yy + zz);
        const double r01 = 2.0 * (xy - wz);
        const double r02 = 2.0 * (xz + wy);
        const double r10 = 2.0 * (xy + wz);
        const double r11 = 1.0 - 2.0 * (xx + zz);
        const double r12 = 2.0 * (yz - wx);
        const double r20 = 2.0 * (xz - wy);
        const double r21 = 2.0 * (yz + wx);
        const double r22 = 1.0 - 2.0 * (xx + yy);

        return std::array<double, 16>{
            r00 * scale.x, r01 * scale.y, r02 * scale.z, translation.x,
            r10 * scale.x, r11 * scale.y, r12 * scale.z, translation.y,
            r20 * scale.x, r21 * scale.y, r22 * scale.z, translation.z,
            0.0, 0.0, 0.0, 1.0,
        };
    }
};

} // namespace proto
