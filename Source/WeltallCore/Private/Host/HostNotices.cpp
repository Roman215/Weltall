#include "Host/HostNotices.h"

#include "Foundation/PathText.h"
#include "Foundation/Result.h"
#include "Host/GameDiscs.h"
#include "Menu/MenuDeviceFiles.h"
#include "Menu/OptionsText.h"

#include <algorithm>
#include <cctype>

namespace Weltall
{
	namespace
	{
		/** Disc images not used that are listed by name; the rest are counted. */
		constexpr std::size_t MostListed = 12;

		void AddParagraph(std::string& Message, std::string_view Paragraph)
		{
			if (Paragraph.empty())
			{
				return;
			}
			if (!Message.empty())
			{
				Message += "\n\n";
			}
			Message += Paragraph;
		}

		/** Why a transfer failed, as the end of a sentence. */
		std::string_view Reason(ETransferFailure Failure)
		{
			const std::size_t Number = static_cast<std::size_t>(Failure);
			return Number == 0 || Number > OptionsText::Discs::Reasons.size() ? std::string_view() : OptionsText::Discs::Reasons[Number - 1];
		}

		std::string FileCount(int32 Count)
		{
			return Count == 1 ? std::string(OptionsText::Saves::OneFile) : OptionsText::Fill(OptionsText::Saves::ManyFiles, {std::to_string(Count)});
		}

		std::string DiscTransferText(const FTransferStatus& Status)
		{
			namespace Text = OptionsText::Discs;
			switch (IsDiscTransfer(Status.Kind) ? Status.State : ETransferState::Idle)
			{
			case ETransferState::Copying:
				if (Status.Kind == EDeviceTransfer::DiscFolder && Status.Files == 0)
				{
					// A folder's disc images are counted before any is copied.
					return OptionsText::Fill(Text::Scanning, {Status.Name, std::to_string(Status.File)});
				}
				return Status.Files > 1
					? OptionsText::Fill(Text::CopyingMany, {Status.Name, std::to_string(Status.File), std::to_string(Status.Files), std::to_string(Status.Percent())})
					: OptionsText::Fill(Text::CopyingOne, {Status.Name, std::to_string(Status.Percent())});
			case ETransferState::Done:
				return OptionsText::Fill(Text::Copied, {FileCount(Status.Files)});
			case ETransferState::Failed:
				if (Status.Failure == ETransferFailure::NoDiscImages)
				{
					return OptionsText::Fill(Text::NoNewDiscs, {Status.Name});
				}
				return Status.Name.empty() ? OptionsText::Fill(Text::NotCopiedNoName, {Reason(Status.Failure)})
										   : OptionsText::Fill(Text::NotCopied, {Status.Name, Reason(Status.Failure)});
			default:
				return {};
			}
		}
	}

	std::string DiscsFoundText(const FGameDiscs& Discs)
	{
		namespace Text = OptionsText::Discs;
		// Files by their place in the Games folder, those of the disc folder by their whole path.
		const auto Shown = [&Discs](const std::filesystem::path& File)
		{
			const std::filesystem::path Relative = File.lexically_relative(Discs.Games());
			const bool bInGames = !Relative.empty() && *Relative.begin() != "..";
			return PathText(bInGames ? Relative : File.lexically_normal());
		};
		const FGameLibrary& Library = Discs.Library();
		std::string Message;
		for (const EDiscRelease Release : Library.Releases())
		{
			AddParagraph(Message, OptionsText::Fill(Text::Found, {std::to_string(DiscNumberOfRelease(Release)), Shown(Library.FileOf(Release))}));
		}
		const std::vector<FLibraryNote>& Notes = Library.Notes();
		if (!Notes.empty())
		{
			std::string NotUsed(Text::NotUsed);
			for (std::size_t Index = 0; Index < std::min(Notes.size(), MostListed); ++Index)
			{
				NotUsed += "\n" + OptionsText::Fill(Text::NotUsedFile, {Shown(Notes[Index].File), Notes[Index].Text()});
			}
			if (Notes.size() > MostListed)
			{
				NotUsed += "\n" + OptionsText::Fill(Text::More, {std::to_string(Notes.size() - MostListed)});
			}
			AddParagraph(Message, NotUsed);
		}
		return Message;
	}

	std::string DiscsMissingText(const FGameDiscs& Discs, const std::filesystem::path* SettingsFile, bool bLooksAgain)
	{
		namespace Text = OptionsText::Discs;
		std::string Message(Text::Missing);
		AddParagraph(Message, OptionsText::Fill(bLooksAgain ? Text::WhereTheyGo : Text::WhereTheyGoToLook, {PathText(Discs.Games())}));
		AddParagraph(Message, SettingsFile != nullptr ? OptionsText::Fill(Text::FolderSetting, {PathText(*SettingsFile)}) : std::string(Text::ChooseFolder));
		if (const std::filesystem::path Chosen = Discs.Chosen(); !Chosen.empty())
		{
			AddParagraph(Message, OptionsText::Fill(Text::ChosenFolder, {PathText(Chosen)}));
		}
		AddParagraph(Message, DiscsFoundText(Discs));
		return Message;
	}

	std::string DiscsMissingInFilesText(const FGameDiscs& Discs)
	{
		namespace Text = OptionsText::Discs;
		std::string Message(Text::Missing);
		AddParagraph(Message, Text::WhereInFiles);
		AddParagraph(Message, DiscsFoundText(Discs));
		return Message;
	}

	std::string DiscsAddedText(const FTransferStatus& Status, const FGameDiscs& Discs)
	{
		std::string Message = DiscTransferText(Status);
		const bool bFirst = Discs.Library().PlayableDisc(1) != nullptr;
		if (bFirst != (Discs.Library().PlayableDisc(2) != nullptr))
		{
			const std::string_view Ready = bFirst ? "1" : "2";
			AddParagraph(Message, OptionsText::Fill(OptionsText::Discs::OneDiscReady, {Ready, bFirst ? "2" : "1", Ready}));
		}
		AddParagraph(Message, DiscsFoundText(Discs));
		return Message;
	}

	std::string GameStoppedText(const FError& Error, bool bStarted, const std::filesystem::path* LogFile, std::string_view Version)
	{
		namespace Text = OptionsText::Stop;
		// The reason as a sentence of its own.
		std::string Why = Error.Message;
		if (!Why.empty())
		{
			Why[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(Why[0])));
			if (Why.back() != '.')
			{
				Why += '.';
			}
		}
		std::string Message(bStarted ? Text::Stopped : Text::CannotStart);
		AddParagraph(Message, Why);
		AddParagraph(Message, LogFile != nullptr ? OptionsText::Fill(Text::Log, {PathText(*LogFile)}) : std::string(Text::LogPicked));
		if (bStarted)
		{
			AddParagraph(Message, Text::SavesKept);
		}
		AddParagraph(Message, OptionsText::Fill(Text::Version, {Version}));
		return Message;
	}

	std::string GameCrashedText(const std::filesystem::path& LogFile, const std::filesystem::path& CrashFile, std::string_view Version)
	{
		namespace Text = OptionsText::Stop;
		std::string Message(Text::Crashed);
		AddParagraph(Message, OptionsText::Fill(Text::CrashFiles, {PathText(LogFile), PathText(CrashFile)}));
		AddParagraph(Message, Text::SavesKept);
		AddParagraph(Message, OptionsText::Fill(Text::Version, {Version}));
		return Message;
	}

	std::string LogSavedText(const FTransferStatus& Status)
	{
		if (Status.Kind != EDeviceTransfer::Log)
		{
			return {};
		}
		switch (Status.State)
		{
		case ETransferState::Done:
			return std::string(OptionsText::Stop::LogSaved);
		case ETransferState::Failed:
			return OptionsText::Fill(OptionsText::Stop::LogNotSaved, {Reason(Status.Failure)});
		default:
			return {};
		}
	}
}
