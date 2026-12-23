#pragma once

#include <atomic>
#include <memory>
#include <vector>

namespace Weltall
{
	/** What display frames are made of, filled again once the frontend, on its thread, has let go of it: its memory stays. */
	template <typename TValue>
	class TDisplayPool
	{
	public:
		/** One that nothing holds, as it was last filled, or a new one. */
		std::shared_ptr<TValue> Take()
		{
			for (const std::shared_ptr<TValue>& Value : Values)
			{
				if (Value.use_count() == 1)
				{
					// The count alone does not put the other thread's last reading before the filling.
					std::atomic_thread_fence(std::memory_order_acquire);
					return Value;
				}
			}
			return Values.emplace_back(std::make_shared<TValue>());
		}

	private:
		std::vector<std::shared_ptr<TValue>> Values;
	};
}
