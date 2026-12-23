#include "WeltallLog.h"

void LogReport(Weltall::EReport Kind, const std::string& Line)
{
	const FString Text = UTF8_TO_TCHAR(Line.c_str());
	switch (Kind)
	{
	case Weltall::EReport::Detail:
		UE_LOG(LogWeltall, Verbose, TEXT("%s"), *Text);
		break;
	case Weltall::EReport::Note:
		UE_LOG(LogWeltall, Log, TEXT("%s"), *Text);
		break;
	case Weltall::EReport::Warning:
		UE_LOG(LogWeltall, Warning, TEXT("%s"), *Text);
		break;
	case Weltall::EReport::Error:
		UE_LOG(LogWeltall, Error, TEXT("%s"), *Text);
		break;
	}
}
