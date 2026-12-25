#include "Achievements/Achievements.h"

#include "Achievements/DiscHash.h"
#include "Foundation/Crc32.h"
#include "Foundation/LittleEndian.h"
#include "Foundation/WholeFiles.h"
#include "Graphics/Png.h"
#include "Host/WebPages.h"

#include <rc_client.h>
#include <rc_error.h>

#include <algorithm>
#include <cstring>
#include <string_view>
#include <system_error>
#include <utility>

namespace Weltall
{
	namespace
	{
		constexpr double RetrySeconds = 60.0;
		/** From this number on the service's set holds words to the player, not achievements. */
		constexpr uint32 FirstWarning = 101000001;
		constexpr std::size_t PicturesAtOnce = 4;
		constexpr int64 MostPicturePixels = 256 * 256;
		constexpr std::string_view SecureAddress = "https://";

		const char* SystemName()
		{
#if defined(_WIN32)
			return "Windows";
#elif defined(__ANDROID__)
			return "Android";
#elif defined(__APPLE__)
			return "Apple";
#else
			return "Linux";
#endif
		}

		std::string AgentOf(rc_client_t* Client, const std::string& Version)
		{
			char Library[64]{};
			rc_client_get_user_agent_clause(Client, Library, sizeof Library);
			return "Weltall/" + Version + " (" + SystemName() + ") " + Library;
		}

		/** Whether the service turned the account down, rather than not answering. */
		bool IsRefusal(int Result)
		{
			return Result == RC_INVALID_CREDENTIALS || Result == RC_EXPIRED_TOKEN || Result == RC_ACCESS_DENIED;
		}

		std::string Text(const char* Words)
		{
			return Words != nullptr ? std::string(Words) : std::string();
		}

		/** Whether Name can be a picture's: it names a file here. */
		bool IsPictureName(std::string_view Name)
		{
			return !Name.empty() && std::ranges::all_of(Name, [](char Character)
			{
				return (Character >= '0' && Character <= '9') || (Character >= 'a' && Character <= 'z') || (Character >= 'A' && Character <= 'Z');
			});
		}

		/** The file beside a state's that keeps what is counted toward the achievements. */
		std::filesystem::path ProgressFile(std::filesystem::path StateFile)
		{
			return StateFile.replace_extension(".achievements");
		}

		std::optional<std::vector<uint8>> FileBytes(const std::filesystem::path& File)
		{
			TResult<std::optional<std::vector<uint8>>> Read = ReadWholeFile(File);
			return Read ? std::move(*Read) : std::nullopt;
		}
	}

	struct FAchievements::FQuestion
	{
		uint32 Number = 0;
		rc_client_server_callback_t Answered = nullptr;
		void* Data = nullptr;

		void Answer(int32 Status, const std::string& Body) const
		{
			rc_api_server_response_t Response{};
			Response.body = Body.c_str();
			Response.body_length = Body.size();
			Response.http_status_code = Status != 0 ? Status : RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR;
			Answered(&Response, Data);
		}
	};

	void FAchievements::FClosing::operator()(rc_client_t* InClient) const
	{
		rc_client_destroy(InClient);
	}

	struct FAchievements::FCallbacks
	{
		static FAchievements& Owner(const rc_client_t* Client)
		{
			return *static_cast<FAchievements*>(rc_client_get_userdata(Client));
		}

		static uint32_t RC_CCONV ReadMemory(uint32_t Address, uint8_t* Bytes, uint32_t Count, rc_client_t* Client)
		{
			return Owner(Client).Memory.Read(Address, {Bytes, Count});
		}

		static void RC_CCONV Ask(const rc_api_request_t* Request, rc_client_server_callback_t Answered, void* Data, rc_client_t* Client)
		{
			FAchievements& Self = Owner(Client);
			// Where it cannot be asked, the library hears so with the next answers, as it does of a server that is not reached.
			const uint32 Number = Self.Web.Ask({Text(Request->url), Text(Request->post_data), Self.Agent});
			Self.Questions.push_back({Number, Answered, Data});
		}

		static void RC_CCONV Log(const char* Message, const rc_client_t* Client)
		{
			Owner(Client).Report(EReport::Warning, "RetroAchievements: " + Text(Message));
		}

		static void RC_CCONV SignedIn(int Result, const char*, rc_client_t* Client, void*)
		{
			FAchievements& Self = Owner(Client);
			if (Result == RC_OK)
			{
				const rc_client_user_t* const User = rc_client_get_user_info(Client);
				Self.Name = Text(User->username);
				Self.Token = Text(User->token);
				Self.Player = Text(User->display_name);
				Self.Problem = ESignInProblem::None;
				Self.WriteAccount();
				Self.LoadSet();
				return;
			}
			if (Result == RC_ABORTED)
			{
				return;
			}
			const bool bRefused = IsRefusal(Result);
			if (!Self.Token.empty() && !bRefused)
			{
				Self.State = EAchievementsState::Unreachable;
				Self.RetryIn = RetrySeconds;
				return;
			}
			Self.SignOut();
			Self.Problem = bRefused ? ESignInProblem::Refused : ESignInProblem::Unreachable;
		}

		static void RC_CCONV SetLoaded(int Result, const char*, rc_client_t* Client, void*)
		{
			FAchievements& Self = Owner(Client);
			switch (Result)
			{
			case RC_OK:
			{
				Self.State = EAchievementsState::Ready;
				const FAchievementsStatus Now = Self.Status();
				Self.Report(EReport::Note, "RetroAchievements: " + std::to_string(Now.Unlocked) + " of " + std::to_string(Now.Count) + " achievements unlocked");
				break;
			}
			case RC_ABORTED:
				break;
			case RC_NO_GAME_LOADED:
				if (!Self.ReleaseHash.empty() && Self.DiscHash != Self.ReleaseHash)
				{
					Self.Report(EReport::Note, "RetroAchievements does not know the disc (" + Self.DiscHash + "): asked for the release it is a copy of");
					Self.DiscHash = Self.ReleaseHash;
					Self.bSetWanted = true;
					break;
				}
				Self.State = EAchievementsState::UnknownDisc;
				Self.Report(EReport::Warning, "RetroAchievements does not know the disc (" + Self.DiscHash + ")");
				break;
			default:
				Self.State = EAchievementsState::Unreachable;
				Self.RetryIn = RetrySeconds;
				break;
			}
		}

		static void RC_CCONV DiscChanged(int Result, const char* Message, rc_client_t* Client, void*)
		{
			FAchievements& Self = Owner(Client);
			if (Result != RC_OK && Result != RC_ABORTED && !Self.ReleaseHash.empty() && Self.DiscHash != Self.ReleaseHash)
			{
				Self.DiscHash = Self.ReleaseHash;
				Self.bSetWanted = true;
			}
			else if (Result != RC_OK && Result != RC_ABORTED)
			{
				Self.Report(EReport::Warning, "RetroAchievements was not told of the disc change: " + Text(Message));
			}
		}

		static void RC_CCONV Happened(const rc_client_event_t* Event, rc_client_t* Client)
		{
			FAchievements& Self = Owner(Client);
			switch (Event->type)
			{
			case RC_CLIENT_EVENT_ACHIEVEMENT_TRIGGERED:
			{
				const rc_client_achievement_t& Unlocked = *Event->achievement;
				if (Unlocked.id >= FirstWarning)
				{
					// Its words to a client it does not know are of hardcore unlocks, which there are none of here.
					Self.Report(EReport::Note, "RetroAchievements: " + Text(Unlocked.title) + ": " + Text(Unlocked.description));
					break;
				}
				const std::string Badge = Unlocked.badge_name;
				Self.NamePicture(Badge, Unlocked.badge_url);
				Self.Notices.push_back({Text(Unlocked.title), static_cast<int32>(Unlocked.points), Badge});
				Self.Report(EReport::Note, "RetroAchievements: unlocked " + Text(Unlocked.title));
				break;
			}
			case RC_CLIENT_EVENT_SERVER_ERROR:
				Self.Report(EReport::Warning, "RetroAchievements answered with an error: " + Text(Event->server_error->error_message));
				break;
			case RC_CLIENT_EVENT_DISCONNECTED:
				Self.Report(EReport::Warning, "RetroAchievements cannot be reached: what was unlocked is sent once it can be");
				break;
			case RC_CLIENT_EVENT_RECONNECTED:
				Self.Report(EReport::Note, "RetroAchievements was reached again, and has everything unlocked");
				break;
			default:
				break;
			}
		}
	};

	FAchievements::FAchievements(IWebPages& InWeb, const std::string& Version, std::filesystem::path InFolder, FReportLine InReport)
		: Web(InWeb), Folder(std::move(InFolder)), Report(std::move(InReport)), Client(rc_client_create(&FCallbacks::ReadMemory, &FCallbacks::Ask))
	{
		rc_client_set_userdata(Client.get(), this);
		// The service allows a port casual mode alone.
		rc_client_set_hardcore_enabled(Client.get(), 0);
		rc_client_set_event_handler(Client.get(), &FCallbacks::Happened);
		rc_client_enable_logging(Client.get(), RC_CLIENT_LOG_LEVEL_WARN, &FCallbacks::Log);
		Agent = AgentOf(Client.get(), Version);
		ReadAccount();
		if (!Token.empty())
		{
			SignInAgain();
		}
	}

	FAchievements::~FAchievements()
	{
		// The library frees what it keeps for a question as the question is answered.
		Report = [](EReport, const std::string&) {};
		while (!Questions.empty())
		{
			for (const FQuestion& Question : std::exchange(Questions, {}))
			{
				rc_api_server_response_t Unanswered{};
				Unanswered.http_status_code = RC_API_SERVER_RESPONSE_CLIENT_ERROR;
				Question.Answered(&Unanswered, Question.Data);
			}
		}
	}

	FAchievementsStatus FAchievements::Status() const
	{
		FAchievementsStatus Now{State, Problem, Player};
		if (IsReady())
		{
			rc_client_user_game_summary_t Summary{};
			rc_client_get_user_game_summary(Client.get(), &Summary);
			Now.Unlocked = static_cast<int32>(Summary.num_unlocked_achievements);
			Now.Count = static_cast<int32>(Summary.num_core_achievements);
		}
		return Now;
	}

	bool FAchievements::SignIn(const std::string& InName, const std::string& Password)
	{
		if (State != EAchievementsState::SignedOut || InName.empty() || Password.empty())
		{
			return false;
		}
		State = EAchievementsState::SigningIn;
		Problem = ESignInProblem::None;
		rc_client_begin_login_with_password(Client.get(), InName.c_str(), Password.c_str(), &FCallbacks::SignedIn, nullptr);
		return State == EAchievementsState::SigningIn;
	}

	void FAchievements::SignInAgain()
	{
		State = EAchievementsState::SigningIn;
		rc_client_begin_login_with_token(Client.get(), Name.c_str(), Token.c_str(), &FCallbacks::SignedIn, nullptr);
	}

	void FAchievements::SignOut()
	{
		State = EAchievementsState::SignedOut;
		Problem = ESignInProblem::None;
		bSetWanted = false;
		Name.clear();
		Token.clear();
		Player.clear();
		Notices.clear();
		rc_client_logout(Client.get());
		std::error_code Ignored;
		std::filesystem::remove(Folder / "Account.txt", Ignored);
	}

	void FAchievements::ReadAccount()
	{
		const std::optional<std::vector<uint8>> Bytes = FileBytes(Folder / "Account.txt");
		if (!Bytes)
		{
			return;
		}
		const std::string Kept(Bytes->begin(), Bytes->end());
		const std::size_t NameEnd = Kept.find('\n');
		if (NameEnd != std::string::npos)
		{
			Name = Kept.substr(0, NameEnd);
			Token = Kept.substr(NameEnd + 1, Kept.find('\n', NameEnd + 1) - NameEnd - 1);
			Player = Name;
		}
	}

	void FAchievements::WriteAccount()
	{
		const std::filesystem::path File = Folder / "Account.txt";
		const std::string Kept = Name + "\n" + Token + "\n";
		if (const std::optional<FError> Unwritten = ReplaceWholeFile(File, {reinterpret_cast<const uint8*>(Kept.data()), Kept.size()}))
		{
			Report(EReport::Warning, "The RetroAchievements sign-in is not kept: " + Unwritten->Message);
			return;
		}
		// The token signs in as the player: on a shared computer nobody else's business.
		std::error_code Ignored;
		std::filesystem::permissions(File, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, Ignored);
	}

	void FAchievements::InsertDisc(const FIso9660& InDisc)
	{
		if (Disc == &InDisc)
		{
			return;
		}
		Disc = &InDisc;
		DiscHash = AchievementsHash(InDisc).value_or(std::string());
		ReleaseHash = UsaReleaseHash(InDisc).value_or(std::string());
		if (rc_client_get_user_info(Client.get()) != nullptr)
		{
			LoadSet();
		}
	}

	void FAchievements::LoadSet()
	{
		if (Disc == nullptr)
		{
			State = EAchievementsState::Loading;
			return;
		}
		if (DiscHash.empty())
		{
			State = EAchievementsState::UnknownDisc;
			return;
		}
		if (IsReady())
		{
			rc_client_begin_change_media(Client.get(), DiscHash.c_str(), &FCallbacks::DiscChanged, nullptr);
			return;
		}
		State = EAchievementsState::Loading;
		rc_client_begin_load_game(Client.get(), DiscHash.c_str(), &FCallbacks::SetLoaded, nullptr);
	}

	void FAchievements::Update(double Seconds)
	{
		if (State == EAchievementsState::Unreachable)
		{
			RetryIn -= Seconds;
			if (RetryIn <= 0.0)
			{
				if (rc_client_get_user_info(Client.get()) != nullptr)
				{
					LoadSet();
				}
				else
				{
					SignInAgain();
				}
			}
		}
		if (std::exchange(bSetWanted, false))
		{
			LoadSet();
		}
		TakeAnswers();
		TakePictures();
		if (State != EAchievementsState::SignedOut)
		{
			rc_client_idle(Client.get());
		}
	}

	void FAchievements::TakeAnswers()
	{
		// An answer may bring the library to its next question, which waits for the next time.
		std::vector<std::pair<FQuestion, FWebAnswer>> Answers;
		std::erase_if(Questions, [&](const FQuestion& Question)
		{
			std::optional<FWebAnswer> Answer = Question.Number != 0 ? Web.TakeAnswer(Question.Number) : FWebAnswer{};
			if (Answer)
			{
				Answers.emplace_back(Question, std::move(*Answer));
			}
			return Answer.has_value();
		});
		for (const auto& [Question, Answer] : Answers)
		{
			Question.Answer(Answer.Status, Answer.Body);
		}
	}

	void FAchievements::StartConsole()
	{
		Memory.StartConsole();
	}

	void FAchievements::Follow(const FGameLoop& Loop, const FGameSession& Session, std::span<const FPadState> HeldPerVblank)
	{
		if (State == EAchievementsState::SignedOut)
		{
			return;
		}
		Memory.Follow(Loop, Session);
		for (const FPadState Held : HeldPerVblank)
		{
			Memory.Vblank(Held);
			if (IsReady())
			{
				rc_client_do_frame(Client.get());
			}
		}
	}

	void FAchievements::ForgetProgress()
	{
		if (IsReady())
		{
			rc_client_reset(Client.get());
		}
	}

	void FAchievements::SaveProgress(const std::filesystem::path& StateFile)
	{
		const std::optional<std::vector<uint8>> Saved = IsReady() ? FileBytes(StateFile) : std::nullopt;
		if (!Saved)
		{
			return;
		}
		// The state's own checksum stands before the counts: they belong to that state alone.
		const uint32 Belongs = Crc32(*Saved);
		std::vector<uint8> Bytes(sizeof Belongs + rc_client_progress_size(Client.get()));
		for (std::size_t Byte = 0; Byte < sizeof Belongs; ++Byte)
		{
			Bytes[Byte] = static_cast<uint8>(Belongs >> (8 * Byte));
		}
		if (rc_client_serialize_progress_sized(Client.get(), Bytes.data() + sizeof Belongs, Bytes.size() - sizeof Belongs) != RC_OK)
		{
			return;
		}
		if (const std::optional<FError> Unwritten = ReplaceWholeFile(ProgressFile(StateFile), Bytes))
		{
			Report(EReport::Warning, "What a save state counted toward the achievements is not kept: " + Unwritten->Message);
		}
	}

	void FAchievements::LoadProgress(const std::filesystem::path& StateFile)
	{
		if (!IsReady())
		{
			return;
		}
		const std::optional<std::vector<uint8>> Saved = FileBytes(StateFile);
		const std::optional<std::vector<uint8>> Counted = FileBytes(ProgressFile(StateFile));
		const bool bBelongs = Saved && Counted && Counted->size() > sizeof(uint32) && LittleEndian::ReadU32(*Counted, 0) == Crc32(*Saved);
		if (!bBelongs || rc_client_deserialize_progress_sized(Client.get(), Counted->data() + sizeof(uint32), Counted->size() - sizeof(uint32)) != RC_OK)
		{
			rc_client_reset(Client.get());
		}
	}

	std::vector<FAchievement> FAchievements::List()
	{
		std::vector<FAchievement> Listed;
		if (!IsReady())
		{
			return Listed;
		}
		rc_client_achievement_list_t* const Found =
			rc_client_create_achievement_list(Client.get(), RC_CLIENT_ACHIEVEMENT_CATEGORY_CORE, RC_CLIENT_ACHIEVEMENT_LIST_GROUPING_LOCK_STATE);
		for (uint32 Bucket = 0; Bucket < Found->num_buckets; ++Bucket)
		{
			for (uint32 Index = 0; Index < Found->buckets[Bucket].num_achievements; ++Index)
			{
				const rc_client_achievement_t& One = *Found->buckets[Bucket].achievements[Index];
				if (One.id >= FirstWarning)
				{
					continue;
				}
				const bool bUnlocked = One.state == RC_CLIENT_ACHIEVEMENT_STATE_UNLOCKED;
				NamePicture(One.badge_name, One.badge_url);
				Listed.push_back({Text(One.title), Text(One.description), static_cast<int32>(One.points), bUnlocked, bUnlocked ? std::string() : One.measured_progress, One.badge_name});
			}
		}
		rc_client_destroy_achievement_list(Found);
		std::ranges::stable_partition(Listed, [](const FAchievement& One) { return !One.bUnlocked; });
		return Listed;
	}

	void FAchievements::NamePicture(const std::string& PictureName, const char* Address)
	{
		if (IsPictureName(PictureName) && Address != nullptr && std::string_view(Address).starts_with(SecureAddress))
		{
			Pictures[PictureName].Address = Address;
		}
	}

	std::filesystem::path FAchievements::PictureFile(const std::string& PictureName) const
	{
		return Folder / "Badges" / (PictureName + ".png");
	}

	const FImageRgba8* FAchievements::Badge(const std::string& PictureName)
	{
		const auto Found = Pictures.find(PictureName);
		if (Found == Pictures.end())
		{
			return nullptr;
		}
		FPicture& Picture = Found->second;
		if (!Picture.bSought)
		{
			Picture.bSought = true;
			const std::optional<std::vector<uint8>> Kept = FileBytes(PictureFile(PictureName));
			TResult<FImageRgba8> Read = Kept ? ReadPng(*Kept, MostPicturePixels) : TResult<FImageRgba8>(MakeError("no picture kept"));
			if (Read)
			{
				Picture.Image = std::move(*Read);
			}
			else
			{
				PicturesWanted.push_back(PictureName);
			}
		}
		return Picture.Image.Pixels.empty() ? nullptr : &Picture.Image;
	}

	void FAchievements::TakePictures()
	{
		std::size_t Waiting = 0;
		for (auto& [PictureName, Picture] : Pictures)
		{
			if (Picture.Question == 0)
			{
				continue;
			}
			const std::optional<FWebAnswer> Answer = Web.TakeAnswer(Picture.Question);
			if (!Answer)
			{
				++Waiting;
				continue;
			}
			Picture.Question = 0;
			const std::span<const uint8> Bytes(reinterpret_cast<const uint8*>(Answer->Body.data()), Answer->Body.size());
			TResult<FImageRgba8> Read = Answer->Status == 200 ? ReadPng(Bytes, MostPicturePixels) : TResult<FImageRgba8>(MakeError("no picture"));
			if (Read)
			{
				Picture.Image = std::move(*Read);
				// Kept for the next session; without it the picture is only asked for again.
				ReplaceWholeFile(PictureFile(PictureName), Bytes);
			}
		}
		for (; Waiting < PicturesAtOnce && !PicturesWanted.empty(); ++Waiting)
		{
			FPicture& Picture = Pictures[PicturesWanted.front()];
			Picture.Question = Web.Ask({Picture.Address, {}, Agent});
			PicturesWanted.pop_front();
		}
	}

	std::optional<FAchievementNotice> FAchievements::TakeNotice()
	{
		if (Notices.empty())
		{
			return std::nullopt;
		}
		FAchievementNotice Next = std::move(Notices.front());
		Notices.pop_front();
		return Next;
	}
}
