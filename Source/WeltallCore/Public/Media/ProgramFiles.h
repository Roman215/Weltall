#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <vector>

namespace Weltall
{
	class FCdImage;
	class FGameFileIndex;

	/** The game's programs the port reads tables from; the kernel is the disc's executable (FPsxExecutable). */
	enum class EProgramFile : uint8
	{
		Battling,
		Field,
		WorldMap,
		Battle,
		MenuMain,
		MenuMember,
		MenuName,
		MenuShop,
		MenuGear,
		BattleEvent,
		BattleSetup,
	};

	/**
	 * A program as it runs, unpacked, its tables where the USA release has them: the Japanese release's, whose code is of
	 * another length, laid out so (LaidOutAsUsa).
	 */
	WELTALLCORE_API TResult<std::vector<uint8>> ReadProgramFile(const FCdImage& Image, const FGameFileIndex& Index, EProgramFile Program);

	/**
	 * The Japanese release's program with the tables the port reads at the USA release's places, their pointers (those in
	 * the code that finds a text included) following them; the rest of it left out, as zeros.
	 */
	WELTALLCORE_API std::vector<uint8> LaidOutAsUsa(EProgramFile Program, const std::vector<uint8>& Japanese);

	/** The same of its kernel: the executable's body, loaded at the same address. */
	WELTALLCORE_API std::vector<uint8> KernelLaidOutAsUsa(const std::vector<uint8>& Japanese);
}
