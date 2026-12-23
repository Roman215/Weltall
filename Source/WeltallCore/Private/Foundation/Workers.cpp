#include "Foundation/Workers.h"

#include <algorithm>

namespace Weltall
{
	void FWorkers::Add(std::function<void()> Work)
	{
		constexpr std::size_t MostWorkers = 8;
		{
			const std::lock_guard<std::mutex> Lock(Guard);
			Waiting.push_back(std::move(Work));
			const std::size_t Processors = std::max(2u, std::thread::hardware_concurrency());
			if (Idle < Waiting.size() && Threads.size() < std::min(Processors - 1, MostWorkers))
			{
				Threads.emplace_back([this]() { Run(); });
			}
		}
		Changed.notify_one();
	}

	void FWorkers::Run()
	{
		std::unique_lock<std::mutex> Lock(Guard);
		for (;;)
		{
			++Idle;
			Changed.wait(Lock, [this]() { return bEnding || !Waiting.empty(); });
			--Idle;
			if (Waiting.empty())
			{
				return;
			}
			std::function<void()> Work = std::move(Waiting.front());
			Waiting.pop_front();
			Lock.unlock();
			Work();
			Work = nullptr;
			Lock.lock();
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
