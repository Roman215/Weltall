#pragma once

#include "Foundation/Report.h"
#include "Logging/LogMacros.h"

#include <string>

WELTALL_API DECLARE_LOG_CATEGORY_EXTERN(LogWeltall, Log, All);

/** A line the core reports (Weltall::FReportLine), in the game's log. */
WELTALL_API void LogReport(Weltall::EReport Kind, const std::string& Line);
