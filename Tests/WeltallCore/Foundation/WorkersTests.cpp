#include "Foundation/Workers.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <atomic>
#include <future>
#include <vector>

using namespace Weltall;

TEST_CASE("Urgent work is done before what was given earlier", "[Foundation]")
{
	constexpr int32 Many = 64;
	constexpr int32 MostThreads = 8;
	FWorkers Workers;
	std::promise<void> Released;
	const std::shared_future<void> Release = Released.get_future().share();
	std::vector<std::future<void>> Held;
	for (int32 Thread = 0; Thread < MostThreads; ++Thread)
	{
		Held.push_back(Workers.Start([Release]() { Release.wait(); }));
	}
	std::atomic<int32> Order = 0;
	std::vector<std::future<int32>> Given;
	for (int32 Work = 0; Work < Many; ++Work)
	{
		Given.push_back(Workers.Start([&Order]() { return Order++; }));
	}
	std::vector<std::future<int32>> Urgent;
	for (int32 Work = 0; Work < 2; ++Work)
	{
		Urgent.push_back(Workers.Start([&Order]() { return Order++; }, true));
	}
	Released.set_value();
	// Threads that take the next work at the same time may come to it in another order.
	CHECK(Urgent[0].get() < 1 + MostThreads);
	CHECK(Urgent[1].get() < 2 + MostThreads);
	int32 Last = 0;
	for (std::future<int32>& Work : Given)
	{
		Last = std::max(Last, Work.get());
	}
	CHECK(Last >= Many - 1);
}
