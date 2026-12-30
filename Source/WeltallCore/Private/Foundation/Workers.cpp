#include "Foundation/Workers.h"

#include <algorithm>
#include <functional>

namespace Weltall
{
	namespace
	{
		std::size_t MostThreads()
		{
			constexpr std::size_t MostWorkers = 8;
			const std::size_t Processors = std::max(2u, std::thread::hardware_concurrency());
			return std::min(Processors - 1, MostWorkers);
		}
	}

	void FWorkers::Add(std::function<void()> Work, EWorkTurn Turn)
	{
		{
			const std::lock_guard<std::mutex> Lock(Guard);
			const auto At = std::ranges::upper_bound(Waiting, Turn, std::ranges::less(), &FWork::Turn);
			Waiting.insert(At, {std::move(Work), Turn});
			if (Idle < Waiting.size() && Threads.size() < MostThreads())
			{
				Threads.emplace_back([this]() { Run(); });
			}
		}
		Changed.notify_one();
	}

	bool FWorkers::CanBegin() const
	{
		const std::size_t Most = MostThreads();
		return !Waiting.empty() && (Waiting.front().Turn != EWorkTurn::Last || AtLast < Most - Most / 4);
	}

	void FWorkers::Run()
	{
		std::unique_lock<std::mutex> Lock(Guard);
		for (;;)
		{
			++Idle;
			Changed.wait(Lock, [this]() { return bEnding || CanBegin(); });
			--Idle;
			if (Waiting.empty())
			{
				return;
			}
			FWork Work = std::move(Waiting.front());
			Waiting.pop_front();
			const std::size_t Last = Work.Turn == EWorkTurn::Last ? 1 : 0;
			AtLast += Last;
			Lock.unlock();
			Work.Do();
			Work.Do = nullptr;
			Lock.lock();
			AtLast -= Last;
		}
	}

	void FWorkers::Finish()
	{
		std::vector<std::thread> Ending;
		{
			const std::lock_guard<std::mutex> Lock(Guard);
			bEnding = true;
			Ending.swap(Threads);
		}
		Changed.notify_all();
		for (std::thread& Thread : Ending)
		{
			Thread.join();
		}
		const std::lock_guard<std::mutex> Lock(Guard);
		bEnding = false;
	}
}
