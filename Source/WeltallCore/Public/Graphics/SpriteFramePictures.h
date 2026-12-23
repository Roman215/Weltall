#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Graphics/SpriteDrawing.h"
#include "Graphics/Texture.h"
#include "Graphics/Vram.h"

#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Weltall
{
	/**
	 * A sprite's frame as the HD packs that hold frames drawn whole name it (Xenogears HD's "xhd_frames"): by what its parts
	 * show and where, whatever order they are drawn in and wherever their texels lie.
	 */
	struct FSpriteFrameName
	{
		uint64 Shown = 0;
		/** The name the frame has facing the other way. */
		uint64 Turned = 0;
		/** The sprite's units to one of its pixels. */
		float Unit = 0.0f;
	};

	/**
	 * The name of the frame Parts draw, their texels read from Vram. None for parts that are no one frame: placed by more
	 * than one matrix, or their pixels of more than one size.
	 */
	WELTALLCORE_API std::optional<FSpriteFrameName> SpriteFrameNameOf(const FVram& Vram, std::span<const FSpriteQuad* const> Parts);

	/** A frame's picture: its file, where it lies in the frame's own pixels from the sprite's place, and how it is shown. */
	struct FSpriteFramePicture
	{
		/** Its number among the pack's files (FSpriteFramePictures::File). */
		uint32 File = 0;
		int16 Left = 0;
		int16 Top = 0;
		int16 Right = 0;
		int16 Bottom = 0;
		/** Drawn turned to face the other way. */
		bool bTurned = false;
		/** The colours another palette of the game's shows it in (FSpriteFramePictures::Shifts), 0 for its own. */
		uint32 Shifts = 0;

		bool operator==(const FSpriteFramePicture&) const = default;
	};

	/**
	 * Where the corners of a frame's picture (its first column and row, its last column, its last row, both) lie from the
	 * corners of one of its parts, whatever has moved the frame since: shares of the way from the part's corner 0 to its
	 * corner 1, and to its corner 2. Unit is the frame's (FSpriteFrameName::Unit). None for a part without an area.
	 */
	WELTALLCORE_API std::optional<std::array<std::array<float, 2>, 4>> SpriteFrameCorners(const FSpriteQuad& Part, const FSpriteFramePicture& Picture, float Unit);

	/** A colour of a frame's first palette, and how far another palette moves it. */
	struct FSpriteColorShift
	{
		std::array<int16, 3> Color{};
		std::array<int16, 3> By{};
	};

	/** The colours a frame shows on each of its own pixels under its picture, where its parts overlap both of them. */
	struct FSpriteFrameColors
	{
		int32 Width = 0;
		int32 Height = 0;
		/** 15-bit colours, 0 for none; Width x Height of them, row by row. */
		std::vector<std::array<uint16, 2>> Pixels;
	};

	/** What a frame's parts show on the pixels Picture covers, as the picture is kept: turned back where it is drawn turned. */
	WELTALLCORE_API FSpriteFrameColors SpriteFrameColorsUnder(const FVram& Vram, std::span<const FSpriteQuad* const> Parts, const FSpriteFramePicture& Picture);

	/**
	 * Moves the picture's colours as the game's other palette moves the frame's own: each pixel as the shifts of the colours
	 * nearest it move them, near both in colour and in place, by where the frame shows each.
	 */
	WELTALLCORE_API void ShiftSpriteFrameColors(FImageRgba8& Image, std::span<const FSpriteColorShift> Shifts, const FSpriteFrameColors& Frame);

	/** The whole pictures a pack holds of sprites' frames, by the frames' names. */
	class FSpriteFramePictures
	{
	public:
		/**
		 * Takes the pictures an index lists ("<name> <file> <left> <top> <right> <bottom> <turned> <shifts>" a line) with the
		 * shifts its table lists ("<number> <count>" and that many colours with their shifts a line); '#' begins a comment.
		 * A name already known keeps its picture. How many it took, or what is wrong with a line.
		 */
		WELTALLCORE_API TResult<std::size_t> Add(std::string_view Index, std::string_view Table);

		std::size_t Num() const { return Pictures.size(); }
		/** The picture of a frame: its own, or where only the frame facing the other way has one, that one turned. */
		WELTALLCORE_API std::optional<FSpriteFramePicture> Find(const FSpriteFrameName& Name) const;
		/** A picture's file as its index names it. */
		const std::string& File(uint32 Number) const { return Files[Number]; }
		std::size_t FileCount() const { return Files.size(); }
		/** The shifts of a picture's number, empty for 0. */
		WELTALLCORE_API std::span<const FSpriteColorShift> Shifts(uint32 Number) const;

	private:
		std::unordered_map<uint64, FSpriteFramePicture> Pictures;
		std::vector<std::string> Files;
		/** The first is none. */
		std::vector<std::vector<FSpriteColorShift>> Tables = std::vector<std::vector<FSpriteColorShift>>(1);
	};
}
