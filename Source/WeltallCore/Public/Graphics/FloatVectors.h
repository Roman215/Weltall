#pragma once

#include "Foundation/Types.h"

#include <array>
#include <cmath>

namespace Weltall
{
	/** Small vectors of floats, laid out as the shaders read them. */
	struct FFloat2
	{
		float X = 0.0f;
		float Y = 0.0f;

		constexpr FFloat2() = default;
		constexpr FFloat2(float InX, float InY) : X(InX), Y(InY) {}

		constexpr FFloat2 operator+(const FFloat2& Other) const { return {X + Other.X, Y + Other.Y}; }
		constexpr FFloat2 operator-(const FFloat2& Other) const { return {X - Other.X, Y - Other.Y}; }
		constexpr FFloat2 operator*(float Scale) const { return {X * Scale, Y * Scale}; }
		constexpr bool operator==(const FFloat2&) const = default;

		constexpr float LengthSquared() const { return X * X + Y * Y; }
		float Length() const { return std::sqrt(LengthSquared()); }
	};

	struct FFloat3
	{
		float X = 0.0f;
		float Y = 0.0f;
		float Z = 0.0f;

		constexpr FFloat3() = default;
		constexpr FFloat3(float InX, float InY, float InZ) : X(InX), Y(InY), Z(InZ) {}
		constexpr explicit FFloat3(const std::array<float, 3>& Point) : X(Point[0]), Y(Point[1]), Z(Point[2]) {}

		constexpr FFloat3 operator+(const FFloat3& Other) const { return {X + Other.X, Y + Other.Y, Z + Other.Z}; }
		constexpr FFloat3 operator-(const FFloat3& Other) const { return {X - Other.X, Y - Other.Y, Z - Other.Z}; }
		constexpr FFloat3 operator-() const { return {-X, -Y, -Z}; }
		constexpr FFloat3 operator*(float Scale) const { return {X * Scale, Y * Scale, Z * Scale}; }
		constexpr FFloat3 operator/(float Divisor) const { return *this * (1.0f / Divisor); }
		constexpr FFloat3& operator+=(const FFloat3& Other) { return *this = *this + Other; }
		constexpr FFloat3& operator*=(float Scale) { return *this = *this * Scale; }
		constexpr bool operator==(const FFloat3&) const = default;

		constexpr float LengthSquared() const { return X * X + Y * Y + Z * Z; }
		float Length() const { return std::sqrt(LengthSquared()); }
		constexpr bool IsZero() const { return X == 0.0f && Y == 0.0f && Z == 0.0f; }

		/** Its direction; zero for one too short to have any. */
		FFloat3 Normalized() const
		{
			constexpr float LeastSquare = 1e-8f;
			const float Square = LengthSquared();
			return Square < LeastSquare ? FFloat3() : *this * (1.0f / std::sqrt(Square));
		}

		constexpr std::array<float, 3> ToArray() const { return {X, Y, Z}; }
	};

	struct FFloat4
	{
		float X = 0.0f;
		float Y = 0.0f;
		float Z = 0.0f;
		float W = 0.0f;

		constexpr FFloat4() = default;
		constexpr FFloat4(float InX, float InY, float InZ, float InW) : X(InX), Y(InY), Z(InZ), W(InW) {}

		constexpr FFloat4 operator+(const FFloat4& Other) const { return {X + Other.X, Y + Other.Y, Z + Other.Z, W + Other.W}; }
		constexpr FFloat4 operator*(float Scale) const { return {X * Scale, Y * Scale, Z * Scale, W * Scale}; }
		constexpr FFloat4& operator*=(float Scale) { return *this = *this * Scale; }
		constexpr bool operator==(const FFloat4&) const = default;
	};

	constexpr float Dot(const FFloat3& A, const FFloat3& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	constexpr FFloat3 Cross(const FFloat3& A, const FFloat3& B) { return {A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X}; }

	/** Alpha of the way from From to To. */
	constexpr float Lerp(float From, float To, float Alpha) { return From + Alpha * (To - From); }
	constexpr FFloat2 Lerp(const FFloat2& From, const FFloat2& To, float Alpha) { return From + (To - From) * Alpha; }
	constexpr FFloat3 Lerp(const FFloat3& From, const FFloat3& To, float Alpha) { return From + (To - From) * Alpha; }

	/** The nearest whole number, halves up. */
	inline int32 RoundToInt(float Value) { return static_cast<int32>(std::floor(Value + 0.5f)); }
}
