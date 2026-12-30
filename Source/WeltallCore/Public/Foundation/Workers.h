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
	/** Whose turn comes first among the work waiting; work of the same turn is done in the order it was given. */
	enum class EWorkTurn : uint8
	{
		First,
		InOrder,
		/** After all the rest, and never on all the threads: some stay free for what comes before it. */
		Last,
	};

	/** Threads that do work as it comes, in its turn: one for each of the processor's but one, eight at most. */
	class FWorkers
	{
	public:
		FWorkers() = default;
		/** Waits for all that was given. */
		~FWorkers() { Finish(); }
		FWorkers(const FWorkers&) = delete;
		FWorkers& operator=(const FWorkers&) = delete;

		/** Has Work done on one of the threads: what it returns is there once it is. */
		template <typename TWork>
		std::future<std::invoke_result_t<TWork>> Start(TWork&& Work, EWorkTurn Turn = EWorkTurn::InOrder)
		{
			const auto Task = std::make_shared<std::packaged_task<std::invoke_result_t<TWork>()>>(std::forward<TWork>(Work));
			std::future<std::invoke_result_t<TWork>> Result = Task->get_future();
			Add([Task]() { (*Task)(); }, Turn);
			return Result;
		}

		/** Waits for all that was given and ends the threads; more work starts them again. */
		WELTALLCORE_API void Finish();

	private:
		struct FWork
		{
			std::function<void()> Do;
			EWorkTurn Turn = EWorkTurn::InOrder;
		};

		WELTALLCORE_API void Add(std::function<void()> Work, EWorkTurn Turn);
		void Run();
		/** Whether the first of the work waiting may be begun. */
		bool CanBegin() const;

		std::mutex Guard;
		std::condition_variable Changed;
		/** In their turn. */
		std::deque<FWork> Waiting;
		/** How many threads are at work whose turn is the last. */
		std::size_t AtLast = 0;
		std::vector<std::thread> Threads;
		std::size_t Idle = 0;
		bool bEnding = false;
	};
}
