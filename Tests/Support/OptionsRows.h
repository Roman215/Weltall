#pragma once

#include "Menu/MenuSettingsPages.h"
#include "Text/MesFont.h"

#include <vector>

namespace Weltall::Testing
{
	/** Checks that each row's label and value fit side by side in the options screen's list and each help line in its strip, and that the font has their letters. */
	void CheckOptionsRowsFit(const std::vector<FSettingsRow>& Rows, const FMesFont& Font);
}
