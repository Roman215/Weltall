#include "Graphics/AffineBlend.h"
#include "Graphics/GteVectors.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <cmath>

using namespace Weltall;

// A frame drawn between two ticks whose views differ: what stands still in the world stays where the ground under it is.
namespace
{
	using FPoint = std::array<float, 3>;

	constexpr FPoint Focus{5200.0f, -300.0f, -4100.0f};
	constexpr float EyeDistance = 1500.0f;

	/** A view turned by Yaw (4096ths) about what it looks at, EyeDistance ahead of its eye. */
	FAffine ViewTurned(int16 Yaw, const FPoint& LooksAt = Focus)
	{
		FAffine View = FAffine::From(RotationYxz({0x120, Yaw, 0}));
		const FPoint Turned = View.Turn(LooksAt);
		View.T = {-Turned[0], -Turned[1], EyeDistance - Turned[2]};
		return View;
	}

	/** A thing standing in the world, turned its own way. */
	FAffine Standing(const FPoint& Place, int16 Turn)
	{
		FAffine Thing = FAffine::From(RotationYxz({0, Turn, 0}));
		Thing.T = Place;
		return Thing;
	}

	float Apart(const FPoint& A, const FPoint& B)
	{
		return std::hypot(A[0] - B[0], A[1] - B[1], A[2] - B[2]);
	}
}

TEST_CASE("What stands still keeps its place on the ground while the view turns between two ticks", "[Graphics][blend]")
{
	// Twenty degrees in a tick, on a map far from the world's middle.
	const FAffine Before = ViewTurned(0);
	const FAffine Latest = ViewTurned(228);
	const FAffine Prop = Standing({Focus[0] + 900.0f, Focus[1], Focus[2] - 700.0f}, 500);
	const FPoint Corner{40.0f, -80.0f, 25.0f};
	for (const float Alpha : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f})
	{
		INFO("alpha " << Alpha);
		const FViewBlend Views = FViewBlend::Make(Before, Focus, Latest, Focus, Alpha);
		const FPoint Seen = Latest.After(Prop).Place(Corner);
		const FPoint Drawn = MoveViewPoint(Views.Move(Before.After(Prop), Latest.After(Prop)), Seen);
		const FPoint Ground = MoveViewPoint(Views.Move(Before, Latest), Seen);
		CHECK(Apart(Drawn, Ground) < 0.05f);
		// The whole view turns about what it looks at, which stays in its middle at its distance.
		CHECK(Apart(Views.Between.Place(Latest.Place(Focus)), {0.0f, 0.0f, EyeDistance}) < 0.05f);
		CHECK(Apart(Views.Between.Place(Seen), ViewTurned(static_cast<int16>(228.0f * Alpha)).Place(Prop.Place(Corner))) < 5.0f);
	}
	// Blended each along its own line instead, the ground would swing out of the middle and the prop slide over it.
	const FPoint Seen = Latest.After(Prop).Place(Corner);
	const FViewMove Ground = BlendedViewMove(Before, Latest, 0.5f);
	CHECK(Apart(MoveViewPoint(Ground, Latest.Place(Focus)), {0.0f, 0.0f, EyeDistance}) > 90.0f);
	CHECK(Apart(MoveViewPoint(BlendedViewMove(Before.After(Prop), Latest.After(Prop), 0.5f), Seen), MoveViewPoint(Ground, Seen)) > 90.0f);
}

TEST_CASE("What moves in the world goes straight from its place in one tick to its place in the next", "[Graphics][blend]")
{
	const FPoint LooksOn{Focus[0] + 60.0f, Focus[1], Focus[2]};
	const FAffine Before = ViewTurned(0);
	const FAffine Latest = ViewTurned(170, LooksOn);
	const FPoint From{Focus[0] - 100.0f, Focus[1], Focus[2]};
	const FPoint To{Focus[0] - 100.0f, Focus[1] - 20.0f, Focus[2] + 48.0f};
	const FViewBlend Views = FViewBlend::Make(Before, Focus, Latest, LooksOn, 0.25f);
	const FPoint Drawn = MoveViewPoint(Views.Move(Before.After(Standing(From, 0)), Latest.After(Standing(To, 0))), Latest.Place(To));
	CHECK(Apart(Drawn, Views.Between.Place(Latest.Place({From[0], From[1] - 5.0f, From[2] + 12.0f}))) < 0.05f);

	// A screen-facing thing keeps facing the screen.
	FAffine Then = FAffine::Identity();
	Then.T = Before.Place(From);
	FAffine Now = FAffine::Identity();
	Now.T = Latest.Place(To);
	const FViewMove Facing = Views.Move(Then, Now);
	for (std::size_t Row = 0; Row < 3; ++Row)
	{
		for (std::size_t Column = 0; Column < 3; ++Column)
		{
			CHECK(Facing[Row][Column] == Catch::Approx(Row == Column ? 1.0f : 0.0f).margin(0.01));
		}
	}
}

TEST_CASE("Between two ticks under one view, and for what goes with the view, the blend moves nothing", "[Graphics][blend]")
{
	const FAffine View = ViewTurned(700);
	const FAffine Prop = View.After(Standing(Focus, 300));
	const FViewBlend Still = FViewBlend::Make(View, Focus, View, Focus, 0.5f);
	CHECK(Still.Between == FAffine::Identity());
	CHECK(Still.Carry == FAffine::Identity());
	CHECK(Still.Move(Prop, Prop) == UnmovedView);

	const FViewBlend Turning = FViewBlend::Make(View, Focus, ViewTurned(800), Focus, 0.5f);
	FAffine Hung = FAffine::Identity();
	Hung.T = {30.0f, -12.0f, 400.0f};
	CHECK(Turning.Move(Hung, Hung) == UnmovedView);
	CHECK_FALSE(Turning.Move(View, ViewTurned(800)) == UnmovedView);
}
