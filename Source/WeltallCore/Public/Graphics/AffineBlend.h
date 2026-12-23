#pragma once

#include "Foundation/Types.h"
#include "Graphics/GteMatrix.h"

#include <array>

namespace Weltall
{
	/** Rows (x, y, z, then the translation) taking a point of the latest frame's view space to where it is drawn between two frames. */
	using FViewMove = std::array<std::array<float, 4>, 3>;

	inline constexpr FViewMove UnmovedView{{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}}};

	WELTALLCORE_API std::array<float, 3> MoveViewPoint(const FViewMove& Move, const std::array<float, 3>& Point);

	/** A GTE matrix as floats: the rotation and scale in units of one, the translation in whole units. */
	struct FAffine
	{
		std::array<std::array<float, 3>, 3> M{};
		std::array<float, 3> T{};

		bool operator==(const FAffine&) const = default;

		static constexpr FAffine Identity() { return {{{{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}}}, {}}; }

		WELTALLCORE_API static FAffine From(const FGteMatrix& Matrix);
		WELTALLCORE_API static FAffine From(const FViewMove& Move);

		/** A point through all of it. */
		WELTALLCORE_API std::array<float, 3> Place(const std::array<float, 3>& Point) const;

		/** A direction through the rotation and scale alone. */
		WELTALLCORE_API std::array<float, 3> Turn(const std::array<float, 3>& Point) const;

		/** The inverse, or false where the matrix flattens space. */
		WELTALLCORE_API bool Invert(FAffine& Inverse) const;

		/** This after Inner. */
		WELTALLCORE_API FAffine After(const FAffine& Inner) const;

		WELTALLCORE_API FViewMove ToMove() const;
	};

	/** Each column's direction and length, and the translation, Alpha of the way from From to To; false where a column turned about. */
	WELTALLCORE_API bool BlendAffine(const FAffine& From, const FAffine& To, float Alpha, FAffine& Blended);

	/**
	 * What takes a point To puts in view space to where a matrix Alpha of the way from From to To puts the same local point
	 * (BlendAffine's); the unmoved view where they do not blend or To flattens space.
	 */
	WELTALLCORE_API FViewMove BlendedViewMove(const FAffine& From, const FAffine& To, float Alpha);

	/**
	 * How what two ticks put in view space, each under its own view, is drawn under the view between the two: blended in the
	 * latest's view space, then moved to the view between, all of it as one. Blended straight from the one view space to the
	 * other instead, each thing would cut across the arc a turning view carries it along by its own distance from the
	 * middle, and what stands still would slide over the ground.
	 */
	struct FViewBlend
	{
		/** The tick before's view space to the latest's. */
		FAffine Carry = FAffine::Identity();
		/** The latest's view space to the drawn view's. */
		FAffine Between = FAffine::Identity();
		float Alpha = 1.0f;

		/** Between the two views (world to view space), which look at BeforeFocus and LatestFocus in the world. */
		WELTALLCORE_API static FViewBlend Make(const FAffine& Before, const std::array<float, 3>& BeforeFocus, const FAffine& Latest,
			const std::array<float, 3>& LatestFocus, float Alpha);

		/** What takes a point To puts in the latest's view space to where it is drawn, From having put the same local point in the tick before's. */
		WELTALLCORE_API FViewMove Move(const FAffine& From, const FAffine& To) const;
	};
}
