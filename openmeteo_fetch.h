#ifndef OPENMETEO_FETCH_H
#define OPENMETEO_FETCH_H

#include <string>

// HTTPS GET. Returns 0 and fills body on HTTP 200. error is a short reason otherwise.
// macOS: openmeteo_fetch_mac.mm. Windows: openmeteo_fetch_win.cpp.
int openMeteoHttpGet(const std::string& url, std::string& body, std::string& error);

#endif
