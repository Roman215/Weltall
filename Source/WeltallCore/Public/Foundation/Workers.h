#pragma once

#include "Foundation/Types.h"

#include <condition_variable>
#include <deque>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace Weltall
{
	/** Threads that do work in the order it is given, the urgent first, started as it comes: one for each of the processor's but one, eight at most. */
	class FWorkers
	{
	public:
		FWorkers() = default;
		/** Waits for all that was given. */
		~FWorkers() { Finish(); }
		FWorkers(const FWorkers&) = delete;
		FWorkers& operator=(const FWorkers&) = delete;

		/** Has Work done on one of the threads, before what is not urgent if bUrgent: what it returns is there once it is. */
		template <typename TWork>
		std::future<std::invoke_result_t<TWork>> Start(TWork&& Work, bool bUrgent = false)
		{
			const auto Task = std::make_shared<std::packaged_task<std::invoke_result_t<TWork>()>>(std::forward<TWork>(Work));
			std::future<std::invoke_result_t<TWork>> Result = Task->get_future();
			Add([Task]() { (*Task)(); }, bUrgent);
			return Result;
		}

		/** Waits for all that was given and ends the threads; more work starts them again. */
		WELTALLCORE_API void Finish();

	private:
		WELTALLCORE_API void Add(std::function<void()> Work, bool bUrgent);
		void Run();

		std::mutex Guard;
		std::condition_variable Changed;
		std::deque<std::function<void()>> Waiting;
		/** How many of those waiting are urgent, the first ones. */
		std::size_t Urgent = 0;
		std::vector<std::thread> Threads;
		std::size_t Idle = 0;
		bool bEnding = false;
	};
}
