#pragma once
#include "Vector3.h"
#include "MathFunctions.h"
#include <stdexcept>
#include <limits>
#include <type_traits>


namespace Math {
    struct Quaternion {
        float w = 1.0f;
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;

        static constexpr Quaternion identity() {
            return {};
        }

        float dot(const Quaternion& other) const {
            validate(*this);
            validate(other);
            return Detail::checkedResult(w * other.w + x * other.x + y * other.y + z * other.z, "Quaternion: dot product overflow");
        }
        float lengthSquared() const {
            return dot(*this);
        }
        float length() const {
            return Math::sqrt(lengthSquared());
        }

        Quaternion normalized() const {
            const float length = this->length();
            if (length == 0.0f) {
                throw std::invalid_argument("Quaternion: cannot normalize zero length");
            }

            return checked({
                w / length,
                x / length,
                y / length,
                z / length
            });
        }

        void normalize() {
            *this = normalized();
        }

        Quaternion conjugate() const {
            validate(*this);
            return { w, -x, -y, -z };
        }

        Quaternion inverse() const {
            const float lengthSquared = this->lengthSquared();

            if (!(lengthSquared > 0.0f) || lengthSquared > std::numeric_limits<float>::max()) {
                throw std::invalid_argument("Quaternion: invalid squared length for inverse");
            }

            const Quaternion q = conjugate();

            return checked({
                q.w / lengthSquared,
                q.x / lengthSquared,
                q.y / lengthSquared,
                q.z / lengthSquared
            });
        }
        Quaternion operator*(const Quaternion& other) const {
            validate(*this);
            validate(other);
            const Vector3 a{ x, y, z };
            const Vector3 b{ other.x, other.y, other.z };
            const Vector3 imaginary =
                b * w +
                a * other.w +
                a.cross(b);
            return checked({ w * other.w - a.dot(b), imaginary.x, imaginary.y, imaginary.z });
        }

        Quaternion& operator*=(const Quaternion& other) {
            *this = *this * other;
            return *this;
        }
        static Quaternion fromAxisAngle( const Vector3& axis, float radians) {
            if (!(radians >= -100.0f * TwoPi && radians <= 100.0f * TwoPi)) {
                throw std::invalid_argument("Quaternion: angle outside supported range");
            }

            const Vector3 direction = axis.normalized();

            if (direction.lengthSquared() == 0.0f) {
                throw std::invalid_argument("Quaternion: rotation axis cannot be zero");
            }
            const float halfAngle = radians * 0.5f;
            const float sine = Math::sin(halfAngle);
            Quaternion q{
                Math::cos(halfAngle),
                direction.x * sine,
                direction.y * sine,
                direction.z * sine
            };

            return q.normalized();
        }
        Vector3 rotate(const Vector3& vector) const {
            const Quaternion q = normalized();
            const Vector3 imaginary{ q.x, q.y, q.z };
            const Vector3 t = 2.0f * imaginary.cross(vector);
            return vector + t * q.w + imaginary.cross(t);
        }
        static Quaternion nlerp( const Quaternion& start, const Quaternion& end, float t) {
            if (!(t >= 0.0f && t <= 1.0f)) {
                throw std::invalid_argument(
                    "Quaternion: interpolation factor outside [0, 1]"
                );
            }
            Quaternion a = start.normalized();
            Quaternion b = end.normalized();
            if (a.dot(b) < 0.0f) {
                b = { -b.w, -b.x, -b.y, -b.z };
            }
            Quaternion result{ a.w + (b.w - a.w) * t, a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t };

            return result.normalized();
        }
    private:
        static void validate(const Quaternion& value) {
            Detail::requireFinite(value.w, "Quaternion: non-finite w");
            Detail::requireFinite(value.x, "Quaternion: non-finite x");
            Detail::requireFinite(value.y, "Quaternion: non-finite y");
            Detail::requireFinite(value.z, "Quaternion: non-finite z");
        }
        static Quaternion checked(Quaternion result) {
            Detail::checkedResult(result.w, "Quaternion: w result overflow");
            Detail::checkedResult(result.x, "Quaternion: x result overflow");
            Detail::checkedResult(result.y, "Quaternion: y result overflow");
            Detail::checkedResult(result.z, "Quaternion: z result overflow");
            return result;
        }
    };
    static_assert(std::is_trivially_copyable_v<Quaternion>, "Quaternion must remain trivially copyable.");
}
