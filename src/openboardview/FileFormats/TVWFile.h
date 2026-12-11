#pragma once

// Teboview / Tebo-ICT (.tvw) boardview reader.
// Ported from eagleview's TeboBoard.cpp (MIT License, Copyright (c) 2019-2020 Pavel Kovalenko),
// reading only what a boardview needs: nets, parts (with BOM value), pins and their pads.

#include "BRDFileBase.h"

#include <deque>
#include <string>
#include <vector>

class TVWFile : public BRDFileBase {
  public:
	explicit TVWFile(std::vector<char> &buf);
	static bool verifyFormat(std::vector<char> &buf);

  private:
	const char *Keep(const std::string &s); // stable storage for the char* fields
	std::deque<std::string> strings_;
};
