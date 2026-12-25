#pragma once

#include "Core/LogRing.h"

#include <string>

void OpenLogger();
void CloseLogger();
bool LoggerEnabled();
bool IsLogFull();
unsigned GetDroppedLogLines();
std::string GetLogFilePath();
const LogRing& GetLogHistory();
void WriteLog(const char* format, ...);
void QueueLogLine(const char* text);

#define LOG(...) WriteLog(__VA_ARGS__)
