#ifndef CSOUND_DISTRHO_UTILS_H
#define CSOUND_DISTRHO_UTILS_H

#include "src/DistrhoDefines.h"

#include <string>

START_NAMESPACE_DISTRHO

class CsoundDistrhoUtils {
public:
    static std::string get_executable_path();

    static std::string get_shared_library_path();

    static std::string get_full_path(const std::string &p_name);
};

END_NAMESPACE_DISTRHO

#endif
