#pragma once

#include "Achievements/ConsoleMemory.h"
#include "Foundation/Report.h"
#include "Graphics/Texture.h"
#include "Menu/MenuAchievements.h"

#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

struct rc_client_t;

namespace Weltall
{
	class FIso9660;
	class IWebPages;

	/** An achievement unlocked, which the player is told over the game. */
	struct FAchievementNotice
	{
		std::string Title;
		int32 Points = 0;
		/** Its picture's name. */
		std::string Badge{};
	};

	/**
	 * The game's achievements at RetroAchievements, followed by its own library as the service gives them: their
	 * conditions are read against the original's memory (FConsoleMemory) at each vertical blank, and what is unlocked is
	 * reported to the player's account. Casual mode only, which is what the service allows a port. Nothing is asked of it
	 * until the player signs in; then the name and a token of the service's are kept, never the password.
	 */
	class FAchievements final : public IMenuAchievements
	{
	public:
		/** Version is the port's own. The account and the pictures are kept in InFolder. InWeb must outlive it. */
		WELTALLCORE_API FAchievements(IWebPages& InWeb, const std::string& Version, std::filesystem::path InFolder, FReportLine InReport);
		WELTALLCORE_API ~FAchievements() override;
		FAchievements(const FAchievements&) = delete;
		FAchievements& operator=(const FAchievements&) = delete;

		WELTALLCORE_API FAchievementsStatus Status() const override;
		WELTALLCORE_API bool SignIn(const std::string& Name, const std::string& Password) override;
		WELTALLCORE_API void SignOut() override;
		WELTALLCORE_API std::vector<FAchievement> List() override;
		WELTALLCORE_API const FImageRgba8* Badge(const std::string& Name) override;

		/** Seconds of real time pass, whether the game runs or is held: answers are taken in and what is due is asked. */
		WELTALLCORE_API void Update(double Seconds);

		/** The disc in the drive, whose achievements are followed. */
		WELTALLCORE_API void InsertDisc(const FIso9660& InDisc);
		/** The console started, or started again. */
		WELTALLCORE_API void StartConsole();
		/** The game ran a frame, the first controller held so at each of its vertical blanks. */
		WELTALLCORE_API void Follow(const FGameLoop& Loop, const FGameSession& Session, std::span<const FPadState> HeldPerVblank);
		/** Another game goes on in place of the one played: what was counted toward the achievements is that one's. */
		WELTALLCORE_API void ForgetProgress();

		/** A save state was written to StateFile, or loaded from it: what is counted toward the achievements goes with it, in a file beside it. */
		WELTALLCORE_API void SaveProgress(const std::filesystem::path& StateFile);
		WELTALLCORE_API void LoadProgress(const std::filesystem::path& StateFile);

		/** The next to be told, the oldest first. */
		WELTALLCORE_API std::optional<FAchievementNotice> TakeNotice();

	private:
		/** What the library calls. */
		struct FCallbacks;

		/** A question of the library's, waiting for the server. */
		struct FQuestion;

		struct FPicture
		{
			std::string Address;
			/** Looked for once a session: in the folder, then at the service. */
			bool bSought = false;
			uint32 Question = 0;
			FImageRgba8 Image;
		};

		struct FClosing
		{
			void operator()(rc_client_t* Client) const;
		};

		void ReadAccount();
		void WriteAccount();
		void SignInAgain();
		/** The disc's achievements asked for, or the disc told as the game's other. */
		void LoadSet();
		void TakeAnswers();
		void TakePictures();
		void NamePicture(const std::string& Name, const char* Address);
		std::filesystem::path PictureFile(const std::string& Name) const;
		bool IsReady() const { return State == EAchievementsState::Ready; }

		IWebPages& Web;
		std::filesystem::path Folder;
		FReportLine Report;
		std::string Agent;
		FConsoleMemory Memory;

		EAchievementsState State = EAchievementsState::SignedOut;
		ESignInProblem Problem = ESignInProblem::None;
		/** The account: its name and token, which the folder's file keeps, and the name as the service shows it. */
		std::string Name;
		std::string Token;
		std::string Player;

		const FIso9660* Disc = nullptr;
		std::string DiscHash;
		/** What the disc is asked for by once the service does not know its own hash: the release it is a copy of. */
		std::string ReleaseHash;
		/** The set is to be asked for with the next update: the library is not asked anew from within its own answer. */
		bool bSetWanted = false;
		/** Seconds until a service that did not answer is asked again. */
		double RetryIn = 0.0;

		std::vector<FQuestion> Questions;
		std::map<std::string, FPicture> Pictures;
		/** The pictures still to be asked for, in order. */
		std::deque<std::string> PicturesWanted;
		std::deque<FAchievementNotice> Notices;
		/** The library's client, closed before what it calls goes. */
		std::unique_ptr<rc_client_t, FClosing> Client;
	};
}
