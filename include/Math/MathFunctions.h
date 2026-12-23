#pragma once
#include "MathConstants.h"
#include <stdexcept>
#include <limits>
#include <cmath>


namespace Math {
	namespace Detail {
		inline void requireFinite(float value, const char* message) {
			if (!std::isfinite(value)) {
				throw std::invalid_argument(message);
			}
		}
		constexpr float checkedResult(float value, const char* message) {
			if (!(value >= -std::numeric_limits<float>::max() &&
				value <= std::numeric_limits<float>::max())) {
				throw std::overflow_error(message);
			}
			return value;
		}
	}

	inline float sqrt(float value) {
		
		if (!std::isfinite(value) || value < 0.0f) {
			throw std::invalid_argument("Cannot find a square root of a number outside of limits");
		}
		if (value == 0) {
			return 0.0f;
		}
		float scale = 1.0f;
		while (value >= 4.0f) {
			value = value / 4.0f;
			scale = scale * 2;
		}
		while (value < 1.0f) {
			value = value * 4.0f;
			scale = scale / 2;
		}
		float guess = value;
		for (int i = 0; i < 20; i++) {
			float nextGuess = 0.5f * (guess + (value / guess));
			if (nextGuess == guess) {
				break;
			}
			guess = nextGuess;
		}
		return Detail::checkedResult(guess * scale, "sqrt: non-finite result");
	}
	constexpr float toRadians(float degrees) {
		if (!(degrees >= -std::numeric_limits<float>::max() &&
			degrees <= std::numeric_limits<float>::max())) {
			throw std::invalid_argument("toRadians: non-finite input");
		}
		const double magnitude = static_cast<double>(degrees) * DegreesToRadians;
		if (magnitude < -std::numeric_limits<float>::max() ||
			magnitude > std::numeric_limits<float>::max()) {
			throw std::overflow_error("toRadians: result outside float range");
		}
		return degrees * DegreesToRadians;
	}
	constexpr float toDegrees(float radians) {
		if (!(radians >= -std::numeric_limits<float>::max() &&
			radians <= std::numeric_limits<float>::max())) {
			throw std::invalid_argument("toDegrees: non-finite input");
		}
		const double magnitude = static_cast<double>(radians) * RadiansToDegrees;
		if (magnitude < -std::numeric_limits<float>::max() ||
			magnitude > std::numeric_limits<float>::max()) {
			throw std::overflow_error("toDegrees: result outside float range");
		}
		return radians * RadiansToDegrees;
	}
	inline float wrapRadians(float radians) {
		if (!std::isfinite(radians) || radians < -100.0f * TwoPi || radians > 100.0f * TwoPi) {
			throw std::invalid_argument(
				"wrapRadians rejects non-finite angles and angles outside the valid range."
			);
		}
		int rotations = static_cast<int>(radians / TwoPi);
		radians -= rotations * TwoPi;
		if (radians >= Pi) {
			radians -= TwoPi;
		}
		if (radians < -Pi) {
			radians += TwoPi;
		}
		return radians;
	}
	inline float sin(float radians) {
		radians = wrapRadians(radians);
		if (radians > HalfPi) {
			radians = Pi - radians;
		}
		else if (radians < -HalfPi) {
			radians = -Pi - radians;
		}
		float radiansSquared = radians * radians;
		float term = radians;
		float result = radians;
		for (int i = 1; i < 6; i++) {
			term *= -radiansSquared / ((2 * i) * (2 * i + 1));
			result += term;
		}

		return Detail::checkedResult(result, "sin: non-finite result");
	}
	inline float cos(float radians) {
		radians = wrapRadians(radians);
		float sign = 1.0f;
		if (radians > HalfPi) {
			radians = Pi - radians;
			sign = -1.0f;
		}
		else if (radians < -HalfPi) {
			radians = -Pi - radians;
			sign = -1.0f;
		}
		float radiansSquared = radians * radians;
		float term = 1.0f;
		float result = 1.0f;
		for (int i = 1; i < 7; i++) {
			term *= -radiansSquared / ((2 * i - 1) * (2 * i));
			result += term;
		}
		return Detail::checkedResult(result * sign, "cos: non-finite result");
	}
}
