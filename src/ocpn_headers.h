#pragma once

// The official header marks DECL_EXP as dllexport. In the Windows plugin the
// OpenCPN symbols are imported from opencpn.exe; create_pi stays exported on
// its own, in logshare_pi.cpp.

// The gcc of the Flatpak 25.08 runtime does not pull <cstdint> in under wx;
// ocpn_plugin.h uses uint64_t and uint8_t.
#include <cstdint>
#include <wx/list.h>

#if defined(__WXMSW__)
#ifdef DECL_EXP
#undef DECL_EXP
#endif
#define DECL_EXP __declspec(dllimport)
#endif

#include "ocpn_plugin.h"
