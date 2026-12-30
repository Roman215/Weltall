#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Graphics/SpriteDrawing.h"
#include "Graphics/Texture.h"
#include "Graphics/Vram.h"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Weltall
{
	class FSpriteFramePoses;

	/** Points of a sprite's plane, or of a picture on it, at the corners of a quad in the order of FSpriteQuad::Corners. */
	using FSpriteCorners = std::array<std::array<float, 2>, 4>;

	/**
	 * A part's corners in the space First has its corners in, moved Across in their units before: its own when it is placed by
	 * the same matrix, else where its matrix puts them there, seen from the front. None where First shows its plane edge on.
	 */
	WELTALLCORE_API std::optional<FSpriteCorners> SpritePartCorners(const FGteMatrix& First, const FSpriteQuad& Part, int32 Across = 0);

	/**
	 * A sprite's frame as the HD packs that hold frames drawn whole name it (Xenogears HD's "xhd_frames"): by what its parts
	 * show and where the original draws them, whatever order they are drawn in and wherever their texels lie.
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
	 * The name of the frame Parts draw, their texels read from Vram, in the space of the first of them. None for parts that
	 * are no one frame: their pixels of more than one size, or every one of them turned.
	 */
	WELTALLCORE_API std::optional<FSpriteFrameName> SpriteFrameNameOf(const FVram& Vram, std::span<const FSpriteQuad* const> Parts, EVramUnits Whose = EVramUnits::Shown);

	/** Whether most of what Parts show has the console's bit 15, which makes it blend where they are semi-transparent. */
	WELTALLCORE_API bool SpriteFrameBlends(const FVram& Vram, std::span<const FSpriteQuad* const> Parts);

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
		/** The pictures it is drawn among (FSpriteFramePictures::Group), 0 for none. */
		uint32 Group = 0;

		bool operator==(const FSpriteFramePicture&) const = default;
	};

	/** The corners of a frame's picture in the space of its first part, Unit the frame's (FSpriteFrameName::Unit). */
	WELTALLCORE_API FSpriteCorners SpriteFrameCorners(const FSpriteFramePicture& Picture, float Unit);

	/**
	 * Where corners in the space of a frame's first part lie from the corners of one of its parts there, whatever has moved the
	 * frame since: shares of the way from the part's corner 0 to its corner 1, and to its corner 2. None for a part without an area.
	 */
	WELTALLCORE_API std::optional<FSpriteCorners> SharesOfSpritePart(const FSpriteCorners& Part, const FSpriteCorners& Corners);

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
	WELTALLCORE_API FSpriteFrameColors SpriteFrameColorsUnder(const FVram& Vram, std::span<const FSpriteQuad* const> Parts, const FSpriteFramePicture& Picture,
		EVramUnits Whose = EVramUnits::Shown);

	/**
	 * Moves the picture's colours as the game's other palette moves the frame's own: each pixel as the shifts of the colours
	 * nearest it move them, near both in colour and in place, by where the frame shows each; by colour alone for a frame of no pixels.
	 */
	WELTALLCORE_API void ShiftSpriteFrameColors(FImageRgba8& Image, std::span<const FSpriteColorShift> Shifts, const FSpriteFrameColors& Frame);

	/** What an HD pack lists of its pictures of sprites' whole frames: its index.txt, tables.txt and parts.txt. */
	struct FSpriteFrameLists
	{
		/** "<name> <file> <left> <top> <right> <bottom> <turned> <shifts> [<group>]" a line. */
		std::string_view Index;
		/** "<number> <count>" and that many colours with their shifts a line. */
		std::string_view Table;
		/**
		 * "<parts' digest> <file> <left> <top> <right> <bottom> <group> <count>" and that many parts "<digest> <left> <top>
		 * <right> <bottom> <way>" a line, then "posed" and each part's middle for a picture that shows them turned.
		 */
		std::string_view Parts;
	};

	/** The whole pictures a pack holds of sprites' frames, by the frames' names, or by their parts. */
	class FSpriteFramePictures
	{
	public:
		WELTALLCORE_API FSpriteFramePictures();
		WELTALLCORE_API ~FSpriteFramePictures();
		FSpriteFramePictures(const FSpriteFramePictures&) = delete;
		FSpriteFramePictures& operator=(const FSpriteFramePictures&) = delete;

		/**
		 * Takes the pictures a pack lists; '#' begins a comment. A name already known keeps its picture. How many it took of
		 * the index, or what is wrong with a line.
		 */
		WELTALLCORE_API TResult<std::size_t> Add(const FSpriteFrameLists& Lists);

		std::size_t Num() const { return Pictures.size(); }
		/** The picture of a frame: its own, or where only the frame facing the other way has one, that one turned. */
		WELTALLCORE_API std::optional<FSpriteFramePicture> Find(const FSpriteFrameName& Name) const;
		/** The frames found by their parts. */
		const FSpriteFramePoses& Poses() const { return *ByParts; }
		/** A picture's file as its index names it. */
		const std::string& File(uint32 Number) const { return Files[Number]; }
		std::size_t FileCount() const { return Files.size(); }
		/** The shifts of a picture's number, empty for 0. */
		WELTALLCORE_API std::span<const FSpriteColorShift> Shifts(uint32 Number) const;
		/** The pictures of a group, each once, those in other colours left out: a sprite that draws one will draw others. Empty for 0. */
		WELTALLCORE_API std::span<const FSpriteFramePicture> Group(uint32 Number) const;

	private:
		/** A pack's lists as they are read: this pack's numbers, names and files, and theirs here. */
		struct FReading;
		bool ReadShifts(std::string_view Line, FReading& Reading);
		bool ReadPicture(std::string_view Line, FReading& Reading);
		bool ReadPose(std::string_view Line, FReading& Reading);
		/** The picture's file and place, which a line of either list has. */
		bool ReadPlace(std::string_view& Line, FReading& Reading, FSpriteFramePicture& Picture);
		/** Puts the picture into the group a line names. */
		void Join(std::string_view GroupName, FReading& Reading, FSpriteFramePicture& Picture);

		std::unordered_map<uint64, FSpriteFramePicture> Pictures;
		std::vector<std::string> Files;
		/** The first is none. */
		std::vector<std::vector<FSpriteColorShift>> Tables = std::vector<std::vector<FSpriteColorShift>>(1);
		/** The first is none. */
		std::vector<std::vector<FSpriteFramePicture>> Groups = std::vector<std::vector<FSpriteFramePicture>>(1);
		std::unique_ptr<FSpriteFramePoses> ByParts;
	};
}
