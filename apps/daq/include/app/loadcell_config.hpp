#pragma once
#include "drivers/ads1256.hpp"
struct LoadCellConfigError { size_t line = 0; const char* message = ""; };
int parse_loadcell_config(const char* text, size_t length, LoadCellConfig& output, LoadCellConfigError& error);
