#include "Foundation/Workers.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <future>
#include <thread>
#include <vector>

using namespace Weltall;

TEST_CASE("Work whose turn is first is done before what was given earlier, and that whose turn is last after it", "[Foundation]")
{
	constexpr int32 Many = 64;
	const std::size_t Threads = std::clamp<std::size_t>(std::thread::hardware_concurrency(), 2, 9) - 1;
	std::vector<std::promise<void>> Held(Threads);
	FWorkers Workers;
	for (std::promise<void>& Each : Held)
	{
		Workers.Start([Release = Each.get_future().share()]() { Release.wait(); });
	}
	std::atomic<int32> Order = 0;
	const auto Give = [&](int32 Count, EWorkTurn Turn)
	{
		std::vector<std::future<int32>> Given;
		for (int32 Work = 0; Work < Count; ++Work)
		{
			Given.push_back(Workers.Start([&Order]() { return Order++; }, Turn));
		}
		return Given;
	};
	std::vector<std::future<int32>> Last = Give(Many, EWorkTurn::Last);
	std::vector<std::future<int32>> InOrder = Give(Many, EWorkTurn::InOrder);
	std::vector<std::future<int32>> First = Give(2, EWorkTurn::First);
	// One thread does it all: two could take work in its turn and come to it in another.
	Held.front().set_value();
	int32 Expected = 0;
	for (std::vector<std::future<int32>>* Given : {&First, &InOrder, &Last})
	{
		for (std::future<int32>& Work : *Given)
		{
			CHECK(Work.get() == Expected++);
		}
	}
	for (std::size_t Thread = 1; Thread < Threads; ++Thread)
	{
		Held[Thread].set_value();
	}
}

TEST_CASE("Work whose turn is last leaves threads free for the rest", "[Foundation]")
{
	if (std::thread::hardware_concurrency() < 5)
	{
		SUCCEED("too few processors for a thread to be kept free");
		return;
	}
	constexpr int32 Many = 64;
	FWorkers Workers;
	std::promise<void> Released;
	const std::shared_future<void> Release = Released.get_future().share();
	std::vector<std::future<void>> Held;
	for (int32 Work = 0; Work < Many; ++Work)
	{
		Held.push_back(Workers.Start([Release]() { Release.wait(); }, EWorkTurn::Last));
	}
	// None of those is over: a thread that began them all the same would leave these waiting forever.
	CHECK(Workers.Start([]() { return 1; }).get() == 1);
	CHECK(Workers.Start([]() { return 2; }, EWorkTurn::First).get() == 2);
	Released.set_value();
	Workers.Finish();
	CHECK(std::ranges::all_of(Held, [](const std::future<void>& Work) { return Work.wait_for(std::chrono::seconds(0)) == std::future_status::ready; }));
}
