#include "Game/WorldMapProgram.h"
#include "Support/GameDiscs.h"
#include "Support/GameLoopSession.h"

#include <catch_amalgamated.hpp>

#include <vector>

using namespace Weltall;

TEST_CASE("The world map's grounds have the names the HD packs give them", "[Game][WorldMap][Content]")
{
	struct FGround
	{
		uint16 Story;
		uint16 Scene;
		uint64 Name;
	};
	// Each ground Xenogears HD has pictures of, with a scene and a value of the story it is entered at.
	const FGround Grounds[] = {
		{24, 1, 0x8E833F1FE478C614}, {198, 1, 0x8AD23BD861446356}, {204, 1, 0x35C92CCB368CF8CE}, {24, 8, 0x887C9997FDC86E5C},
		{24, 9, 0xDDDB1915932100C7}, {24, 16, 0x2FA7AB158B68258E}, {24, 17, 0x090C3B7D9026A712},
	};
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	for (const FGround& Ground : Grounds)
	{
		CAPTURE(Ground.Story, Ground.Scene);
		const auto Game = Testing::FGameLoopSession::Start(*Disc);
		FGameState& State = Game->Session->Game();
		State.SetSavedEventVariable(0, Ground.Story);
		State.SetWorldMapPlace(static_cast<uint16>(0x400 + Ground.Scene), 1, 0xC00, Ground.Scene);
		const auto Started = FWorldMapProgram::Start(*Game->Session);
		INFO((Started ? std::string() : Started.Error().Message));
		REQUIRE(Started);
		FWorldMapProgram& Program = **Started;
		for (int32 Frame = 0; Frame < FWorldMapProgram::EntryFadeFrames + 1 && Program.Drawing().GroundName() == 0; ++Frame)
		{
			const std::vector<FPadState> Vblanks(static_cast<std::size_t>(Program.VblanksPerFrame()));
			REQUIRE_FALSE(Program.Frame(Vblanks));
		}
		CHECK(Program.Drawing().GroundName() == Ground.Name);
	}
}
