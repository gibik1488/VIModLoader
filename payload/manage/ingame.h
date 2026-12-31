#pragma once
#include "install.h"

namespace manage {

std::string list_text(const std::vector<Unit>& on, const std::vector<Unit>& off, const std::vector<Unit>& usb);
int grant(const std::string& wishes, const Folders& f, void (*told)(const std::string& key, bool on, Why why));

}
