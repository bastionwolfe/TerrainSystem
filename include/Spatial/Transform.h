#pragma once
#include "Math/Vector3.h"
#include "Math/Quaternion.h"
#include <type_traits>


namespace Spatial {
	struct Transform {
		Math::Vector3 position;
		Math::Quaternion rotation;
		Math::Vector3 scale = { 1.0f,1.0f,1.0f };

		void translateWorld(const Math::Vector3& displacement) {
			const Math::Vector3 nextPosition = position + displacement;
			position = nextPosition;
		}
		void translateLocal(const Math::Vector3& displacement) {
			translateWorld(rotation.rotate(displacement));
		}
		void rotateWorld(const Math::Quaternion& delta) {
			const Math::Quaternion nextRotation = (delta * rotation).normalized();
			rotation = nextRotation;
		}

		void rotateLocal(const Math::Quaternion& delta) {
			const Math::Quaternion nextRotation = (rotation * delta).normalized();
			rotation = nextRotation;
		}
		Math::Vector3 transformPoint(const Math::Vector3& point) const {
			return position + transformVector(point);
		}
		Math::Vector3 inverseTransformPoint(const Math::Vector3& point) const {
			return inverseTransformVector(point - position);
		}
		Math::Vector3 transformDirection(const Math::Vector3& direction) const {
			return rotation.rotate(direction);
		}
		Math::Vector3 inverseTransformDirection(const Math::Vector3& direction) const {
			return rotation.inverse().rotate(direction);
		}
		Math::Vector3 transformVector(const Math::Vector3& vector) const {
			return rotation.rotate(vector.componentMultiply(scale));
		}
		Math::Vector3 inverseTransformVector(const Math::Vector3& vector) const {
			return rotation.inverse().rotate(vector).componentDivide(scale);
		}
		void reset() {
			*this = Transform{};
		}
	};
	static_assert(std::is_trivially_copyable_v<Transform>, "Transform must remain trivially copyable.");
}
