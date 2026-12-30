#include "Media/DiscIdentification.h"

#include "Foundation/Sha1.h"
#include "Media/PsxExecutable.h"

#include <algorithm>
#include <array>
#include <string_view>
#include <vector>

namespace Weltall
{
	namespace
	{
		struct FKnownDisc
		{
			FDiscIdentity Identity;
			std::string_view BootExecutable;
			std::string_view ExecutableSha1;
		};

		constexpr std::array KnownDiscs = {
			FKnownDisc{{EDiscRelease::UsaDisc1, 1, "Xenogears (USA) Disc 1", false, false, true},
				"SLUS_006.64", "560bbdbeb9264c935294ecad5a3d4ab230a006a9"},
			FKnownDisc{{EDiscRelease::UsaDisc2, 2, "Xenogears (USA) Disc 2", false, false, true},
				"SLUS_006.69", "a378608389f04456925c6afaccb644ab90eaff30"},
			FKnownDisc{{EDiscRelease::UndubDisc1, 1, "Xenogears (USA undub) Disc 1"},
				"SLUS_006.64", "1e21636bc067bd3873b78be3d72978c8038daca0"},
			FKnownDisc{{EDiscRelease::UndubDisc2, 2, "Xenogears (USA undub) Disc 2"},
				"SLUS_006.69", "2d9a51f9d6fc6855118fc217002edaef30dadec6"},
			FKnownDisc{{EDiscRelease::JapanDisc1, 1, "Xenogears (Japan) Disc 1", false, true},
				"SLPS_011.60", "3f9633f80213427f55894cda9fc8c3346ecf31b4"},
			FKnownDisc{{EDiscRelease::JapanDisc2, 2, "Xenogears (Japan) Disc 2", false, true},
				"SLPS_011.61", "15dae4421e0db5d864b5cada59dfcc786f323c9b"},
			// The French translation, built on the undub's patch: with the English voices, and with the Japanese.
			FKnownDisc{{EDiscRelease::UsaDisc1, 1, "Xenogears (French translation) Disc 1", true},
				"SLUS_006.64", "3fd5d978b4ee6a3452827f5beaad5424c6925bfa"},
			FKnownDisc{{EDiscRelease::UsaDisc2, 2, "Xenogears (French translation) Disc 2", true},
				"SLUS_006.69", "36329b2840293a96b544416d8bd05a45bc7868b8"},
			FKnownDisc{{EDiscRelease::UndubDisc1, 1, "Xenogears (French translation, Japanese voices) Disc 1", true},
				"SLUS_006.64", "308c08f84d1d61c5c1de527b14e8932d795fca9d"},
			FKnownDisc{{EDiscRelease::UndubDisc2, 2, "Xenogears (French translation, Japanese voices) Disc 2", true},
				"SLUS_006.69", "f887847e031eaeb3a83f81c478b8b18bed56ffbe"},
		};

		/**
		 * The releases a patch may rewrite: the SHA-1 of the executable with the parts such a patch changes zeroed
		 * (CodeSha1), the rest being its code.
		 */
		constexpr std::array PatchableDiscs = {
			FKnownDisc{{EDiscRelease::UsaDisc1, 1, "Xenogears (USA, patched) Disc 1", true, false, true},
				"SLUS_006.64", "2b73d06d77d070fdab8551673fef2fa6df1ab02b"},
			FKnownDisc{{EDiscRelease::UsaDisc2, 2, "Xenogears (USA, patched) Disc 2", true, false, true},
				"SLUS_006.69", "c064945d20841ed1aae956cad4eb44d0a5b925e2"},
			// With the Japanese commands (the Italian translation's, and other patches'): the USA's code but for the face buttons' swap.
			FKnownDisc{{EDiscRelease::UsaDisc1, 1, "Xenogears (USA, patched, Japanese commands) Disc 1", true, true, true},
				"SLUS_006.64", "ed2332cf23f671baa8dc60f993ee99e2e557ac9f"},
			FKnownDisc{{EDiscRelease::UsaDisc2, 2, "Xenogears (USA, patched, Japanese commands) Disc 2", true, true, true},
				"SLUS_006.69", "36e368d547c92f8f9a19a9afe45f2ba83ee06521"},
			// The Russian translation: the USA's code but for its narrow letters, its field's windows and the speed they type at.
			FKnownDisc{{EDiscRelease::UsaDisc1, 1, "Xenogears (Russian translation) Disc 1", true},
				"XENOGEAR.EXE", "04f534eae7e682b1cb52af61d904154e783b4b88"},
			FKnownDisc{{EDiscRelease::UsaDisc2, 2, "Xenogears (Russian translation) Disc 2", true},
				"XENOGEAR.EXE", "826bc8b31b99391215e659b7e3ed0e71dd018b48"},
			FKnownDisc{{EDiscRelease::UsaDisc1, 1, "Xenogears (System ID mod) Disc 1", true},
				"SLUS_006.64", "cb013f5e1cea848656e7220cd2eb3d9eab5d121c"},
			FKnownDisc{{EDiscRelease::UsaDisc2, 2, "Xenogears (System ID mod) Disc 2", true},
				"SLUS_006.69", "6fcec535001ddc0852cb943200e97da258fa863f"},
		};

		/** Whether a disc of the game boots a program of that name, whatever its release. */
		bool IsKnownName(std::string_view BootPath)
		{
			const auto Boots = [BootPath](const FKnownDisc& Known) { return Known.BootExecutable == BootPath; };
			return std::ranges::any_of(KnownDiscs, Boots) || std::ranges::any_of(PatchableDiscs, Boots);
		}

		/**
		 * What a patch of the game's data rewrites in the executable: the file index, for the files it moves or
		 * resizes, and the boot notice's packed picture, which runs to the end of the body.
		 */
		constexpr uint32 FileIndexAddress = 0x80010004;
		constexpr uint32 FileIndexEnd = 0x80018004;
		constexpr uint32 BootPictureAddress = 0x8004EABC;

		/**
		 * The code patches write that Weltall does not run, its own doing the same: the undub's two calls of its movie
		 * subtitles (their code lies in the file index's spare slots), the speed the kernel types a message at, and where in the
		 * glyph map a number's characters start (NumberGlyphsStart reads it).
		 */
		struct FCodeSpan
		{
			uint32 From = 0;
			uint32 End = 0;
		};
		constexpr std::array PatchedCode = {FCodeSpan{0x800289DC, 0x800289E4}, FCodeSpan{0x80046208, 0x8004620C}, FCodeSpan{0x80034964, 0x80034968},
			FCodeSpan{0x80033B10, 0x80033B11}};

		/** The executable with those parts zeroed, hashed: empty where it is not a program of the game's shape. */
		std::string CodeSha1(std::span<const uint8> Executable)
		{
			const TResult<FPsxExecutable> Parsed = FPsxExecutable::Parse(std::vector<uint8>(Executable.begin(), Executable.end()));
			if (!Parsed || !Parsed->Contains(FileIndexAddress, FileIndexEnd - FileIndexAddress) || !Parsed->Contains(BootPictureAddress, 4))
			{
				return {};
			}
			std::vector<uint8> Code(Executable.begin(), Executable.end());
			const uint32 Load = Parsed->LoadAddress();
			const auto Clear = [&Code, Load](uint32 From, uint32 To)
			{
				std::fill(Code.begin() + FPsxExecutable::HeaderSize + (From - Load), Code.begin() + FPsxExecutable::HeaderSize + (To - Load), uint8{0});
			};
			Clear(FileIndexAddress, FileIndexEnd);
			for (const FCodeSpan& Span : PatchedCode)
			{
				Clear(Span.From, Span.End);
			}
			Clear(BootPictureAddress, Load + static_cast<uint32>(Parsed->Body().size()));
			return FSha1::ToHex(FSha1::Hash(Code));
		}
	}

	std::string_view DiscReleaseId(EDiscRelease Release)
	{
		switch (Release)
		{
		case EDiscRelease::UsaDisc1: return "usa.disc1";
		case EDiscRelease::UsaDisc2: return "usa.disc2";
		case EDiscRelease::UndubDisc1: return "usa.undub.disc1";
		case EDiscRelease::UndubDisc2: return "usa.undub.disc2";
		case EDiscRelease::JapanDisc1: return "jpn.disc1";
		case EDiscRelease::JapanDisc2: return "jpn.disc2";
		}
		return {};
	}

	uint8 DiscNumberOfRelease(EDiscRelease Release)
	{
		return Release == EDiscRelease::UsaDisc2 || Release == EDiscRelease::UndubDisc2 || Release == EDiscRelease::JapanDisc2 ? 2 : 1;
	}

	EDiscRelease GameplayRelease(EDiscRelease Release)
	{
		return DiscNumberOfRelease(Release) == 2 ? EDiscRelease::UsaDisc2 : EDiscRelease::UsaDisc1;
	}

	bool IsJapaneseRelease(EDiscRelease Release)
	{
		return Release == EDiscRelease::JapanDisc1 || Release == EDiscRelease::JapanDisc2;
	}

	bool HasJapaneseVoices(EDiscRelease Release)
	{
		return Release == EDiscRelease::UndubDisc1 || Release == EDiscRelease::UndubDisc2 || IsJapaneseRelease(Release);
	}

	std::array<EDiscRelease, 2> ReleasesOfDisc(EDiscRelease Release, uint8 Number)
	{
		if (IsJapaneseRelease(Release))
		{
			const EDiscRelease Japanese = Number == 2 ? EDiscRelease::JapanDisc2 : EDiscRelease::JapanDisc1;
			return {Japanese, Japanese};
		}
		const EDiscRelease Usa = Number == 2 ? EDiscRelease::UsaDisc2 : EDiscRelease::UsaDisc1;
		const EDiscRelease Undub = Number == 2 ? EDiscRelease::UndubDisc2 : EDiscRelease::UndubDisc1;
		return HasJapaneseVoices(Release) ? std::array{Undub, Usa} : std::array{Usa, Undub};
	}

	std::span<const EDiscRelease> VoiceReleases(EDiscRelease Release)
	{
		static constexpr std::array English{EDiscRelease::UsaDisc1, EDiscRelease::UsaDisc2, EDiscRelease::UndubDisc1, EDiscRelease::UndubDisc2};
		static constexpr std::array Japanese{EDiscRelease::JapanDisc1, EDiscRelease::JapanDisc2};
		return IsJapaneseRelease(Release) ? std::span<const EDiscRelease>(Japanese) : std::span<const EDiscRelease>(English);
	}

	TResult<FDiscIdentity> IdentifyDisc(const FIso9660& Disc)
	{
		auto BootPath = FindBootExecutable(Disc);
		if (!BootPath)
		{
			return BootPath.Error();
		}
		if (!IsKnownName(*BootPath))
		{
			return MakeError("not a supported disc (boot executable " + *BootPath + ")");
		}
		auto Executable = Disc.ReadFile(*BootPath);
		if (!Executable)
		{
			return Executable.Error();
		}
		return IdentifyExecutable(*BootPath, *Executable);
	}

	TResult<FDiscIdentity> IdentifyExecutable(std::string_view BootPath, std::span<const uint8> Executable)
	{
		const std::string Hash = FSha1::ToHex(FSha1::Hash(Executable));
		for (const FKnownDisc& Known : KnownDiscs)
		{
			if (BootPath == Known.BootExecutable && Hash == Known.ExecutableSha1)
			{
				return Known.Identity;
			}
		}
		if (!IsKnownName(BootPath))
		{
			return MakeError("not a supported disc (boot executable " + std::string(BootPath) + ")");
		}
		const std::string Code = CodeSha1(Executable);
		for (const FKnownDisc& Patchable : PatchableDiscs)
		{
			if (BootPath == Patchable.BootExecutable && Code == Patchable.ExecutableSha1)
			{
				return Patchable.Identity;
			}
		}
		return MakeError(std::string(BootPath) + " is a supported disc, but this release of it is not (executable " + Hash + ")");
	}
}
