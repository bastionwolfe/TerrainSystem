#pragma once
#include <stdexcept>
#include <type_traits>
#include "MathFunctions.h"


namespace Math {
	struct Vector3 {
		float x = 0.0f;
		float y = 0.0f;
		float z = 0.0f;

		Vector3 operator+(const Vector3& other) const {
			validate(*this);
			validate(other);
			return checked({x + other.x, y + other.y, z + other.z});
		}
		Vector3 operator-(const Vector3& other) const {
			validate(*this);
			validate(other);
			return checked({x - other.x, y - other.y, z - other.z});
		}
		Vector3 operator*(float scalar) const {
			validate(*this);
			Detail::requireFinite(scalar, "Vector3: non-finite scalar");
			return checked({x * scalar, y * scalar, z * scalar});
		}
		Vector3 operator/(float scalar) const {
			validate(*this);
			Detail::requireFinite(scalar, "Vector3: non-finite scalar");
			if (scalar == 0.0f) {
				throw std::invalid_argument("V3: cannot divide by 0");
			}
			return checked({x / scalar, y / scalar, z / scalar});
		}
		Vector3& operator+=(const Vector3& other) {
			*this = *this + other;
			return *this;
		}
		Vector3& operator-=(const Vector3& other) {
			*this = *this - other;
			return *this;
		}
		Vector3& operator*=(float scalar) {
			*this = *this * scalar;
			return *this;
		}
		Vector3& operator/=(float scalar) {
			*this = *this / scalar;
			return *this;
		}
		float lengthSquared() const {
			validate(*this);
			return Detail::checkedResult(x * x + y * y + z * z, "Vector3: squared length overflow");
		}
		float length() const {
			return Math::sqrt(lengthSquared());
		}
		Vector3 normalized() const {
			const float length = this->length();
			if (length == 0.0f) {
				if (x != 0.0f || y != 0.0f || z != 0.0f) {
					throw std::underflow_error("Vector3: nonzero vector length underflow");
				}
				return {};
			}
			return *this / length;
		}
		void normalize() {
			*this = normalized();
		}
		float dot(const Vector3& other) const {
			validate(*this);
			validate(other);
			return Detail::checkedResult(x * other.x + y * other.y + z * other.z, "Vector3: dot product overflow");
		}
		Vector3 cross(const Vector3& other) const {
			validate(*this);
			validate(other);
			return checked({y * other.z - z * other.y, z * other.x - x * other.z, x * other.y - y * other.x});
		}
		Vector3 componentMultiply(const Vector3& other) const {
			validate(*this);
			validate(other);
			return checked({ x * other.x, y * other.y, z * other.z });
		}
		Vector3 componentDivide(const Vector3& other) const {
			validate(*this);
			validate(other);
			if (other.x == 0 || other.y == 0 || other.z == 0) {
				throw std::invalid_argument("componentDivide cannot divide by 0");
			}
			return checked({ x / other.x, y / other.y, z / other.z });
		}
	private:
		static void validate(const Vector3& vector) {
			Detail::requireFinite(vector.x, "Vector3: non-finite x");
			Detail::requireFinite(vector.y, "Vector3: non-finite y");
			Detail::requireFinite(vector.z, "Vector3: non-finite z");
		}
		static Vector3 checked(Vector3 result) {
			Detail::checkedResult(result.x, "Vector3: x result overflow");
			Detail::checkedResult(result.y, "Vector3: y result overflow");
			Detail::checkedResult(result.z, "Vector3: z result overflow");
			return result;
		}
	};
	static_assert(std::is_trivially_copyable_v<Vector3>, "Vector3 must remain trivially copyable.");
	inline Vector3 operator*(float scalar, const Vector3& vector) {
		return vector * scalar;
	}
}
