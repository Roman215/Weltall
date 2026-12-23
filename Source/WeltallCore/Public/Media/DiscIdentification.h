#pragma once

#include "Foundation/Result.h"
#include "Media/Iso9660.h"

#include <array>
#include <span>
#include <string_view>

namespace Weltall
{
	/** The exact disc releases Weltall can read. Offsets inside the game differ between releases. */
	enum class EDiscRelease : uint8
	{
		UsaDisc1,
		UsaDisc2,
		UndubDisc1,
		UndubDisc2,
		JapanDisc1,
		JapanDisc2,
	};

	/** Stable directory name for a disc's locally extracted assets. */
	WELTALLCORE_API std::string_view DiscReleaseId(EDiscRelease Release);
	/** One or two, independently of the disc's language. */
	WELTALLCORE_API uint8 DiscNumberOfRelease(EDiscRelease Release);
	/** The USA disc whose programs' layout the release is read by: its own, or the one the Japanese release's are laid out as (ProgramFiles.h). */
	WELTALLCORE_API EDiscRelease GameplayRelease(EDiscRelease Release);
	/** The Japanese release, whose text, saves and buttons are its own; the undub is the USA's with its voices. */
	WELTALLCORE_API bool IsJapaneseRelease(EDiscRelease Release);
	/** Whether the release's voices are the Japanese ones: the undub's and the Japanese release's. */
	WELTALLCORE_API bool HasJapaneseVoices(EDiscRelease Release);
	/**
	 * The releases disc Number (one or two) of a game played from Release may be, the first there is taken: of the kind
	 * played first, then of the other kind (USA discs and the undub's go together); the Japanese release's alone.
	 */
	WELTALLCORE_API std::array<EDiscRelease, 2> ReleasesOfDisc(EDiscRelease Release, uint8 Number);
	/** The releases whose discs' voices a game played from Release can use; the Japanese release's voices go with its own text alone. */
	WELTALLCORE_API std::span<const EDiscRelease> VoiceReleases(EDiscRelease Release);

	/** The two games a player's discs may be of: the USA release's (with the undub and the translations made from it) and the Japanese. */
	enum class EDiscEdition : uint8
	{
		Usa,
		Japanese,
	};

	struct FDiscIdentity
	{
		EDiscRelease Release;
		/** 1 or 2: which of the game's two discs this is. */
		uint8 DiscNumber;
		const char* Title;
		/**
		 * A patched copy of the release (a translation, a mod), which plays in its place: its data patched, and its
		 * executable's code the release's byte for byte, only its file index (where each file lies, its size), the boot
		 * notice's picture and code Weltall does not run its own (the undub's movie subtitles, the text's speed); or a
		 * translation's own program Weltall knows (the French translation's).
		 */
		bool bPatched = false;
		/**
		 * The Japanese commands of the Italian translation and of other patches: the kernel swaps the first controller's face
		 * buttons before the release's map (FKernelPad::SwapFaceButtons), so Circle confirms and Square jumps, as in the
		 * Japanese release, whose discs have them too.
		 */
		bool bJapaneseCommands = false;
		/** The USA release's program, its code byte for byte but where a patch rewrites it (the Japanese commands' swap aside). */
		bool bUsaProgram = false;
	};

	/**
	 * Recognizes a disc by its boot executable: the file name gives the disc, the file's hash gives
	 * the exact release. Different rips of the same disc therefore match, whatever their other files.
	 * A disc whose executable differs from the USA release's only where a patch of the game's data or
	 * code that Weltall does not run rewrites it is that release, patched; so is a French translation's disc.
	 */
	WELTALLCORE_API TResult<FDiscIdentity> IdentifyDisc(const FIso9660& Disc);

	/** IdentifyDisc of a boot executable by its name on the disc and its file's bytes. */
	WELTALLCORE_API TResult<FDiscIdentity> IdentifyExecutable(std::string_view BootPath, std::span<const uint8> Executable);
}
