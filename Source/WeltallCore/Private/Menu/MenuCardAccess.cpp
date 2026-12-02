#include "Menu/MenuCardAccess.h"

namespace Weltall
{
	namespace
	{
		constexpr int32 LoadPieces = 32;
		constexpr int32 SavePieces = 31;
		constexpr int32 VblanksPerSecond = 60;

		/** The console's card: a sector read in two vblanks and written in three, a piece being two sectors. */
		constexpr int32 LoadPiece = 4;
		/** The last read, then the save's checksum, the state and the Gear tables read from the disc. */
		constexpr int32 LoadLastPiece = 25;
		/** The temporary file erased, made and opened, and the save's header written before its first piece. */
		constexpr int32 SaveBefore = 18;
		constexpr int32 SaveFirstPiece = 7;
		constexpr int32 SavePiece = 6;
		/** The last write, then the file closed and renamed. */
		constexpr int32 SaveLastPiece = 14;
	}

	FCardAccessTiming CardAccessTiming(ECardAnimation Animation, bool bLoading)
	{
		FCardAccessTiming Timing;
		const int32 Count = bLoading ? LoadPieces : SavePieces;
		int32 Seconds = 0;
		switch (Animation)
		{
		case ECardAnimation::Off:
			return Timing;
		case ECardAnimation::Original:
			if (bLoading)
			{
				Timing.Pieces.assign(Count, LoadPiece);
				Timing.Pieces.back() = LoadLastPiece;
			}
			else
			{
				Timing.Before = SaveBefore;
				Timing.Pieces.assign(Count, SavePiece);
				Timing.Pieces.front() = SaveFirstPiece;
				Timing.Pieces.back() = SaveLastPiece;
			}
			return Timing;
		case ECardAnimation::OneSecond:
			Seconds = 1;
			break;
		case ECardAnimation::TwoSeconds:
			Seconds = 2;
			break;
		case ECardAnimation::ThreeSeconds:
			Seconds = 3;
			break;
		}
		// The chosen time spread over the pieces, the gauge growing evenly.
		const int32 Total = Seconds * VblanksPerSecond;
		for (int32 Piece = 0; Piece < Count; ++Piece)
		{
			Timing.Pieces.push_back((Piece + 1) * Total / Count - Piece * Total / Count);
		}
		return Timing;
	}
}
