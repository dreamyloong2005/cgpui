#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// Zero only after the worker, linked core code and C++ runtime checks succeed.
// No C++ objects or exceptions cross this boundary.
int cgpui_mobile_probe(void);

#ifdef __cplusplus
}
#endif
