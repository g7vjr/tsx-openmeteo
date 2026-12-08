#include "openmeteo_fetch.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <winhttp.h>

#include <string>
#include <vector>

namespace {

std::wstring widen(const std::string& text)
{
    if (text.empty())
        return std::wstring();
    const int chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str(), -1, NULL, 0);
    if (chars <= 1)
        return std::wstring();
    std::wstring out(static_cast<size_t>(chars), L'\0');
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str(), -1, &out[0], chars) <= 0)
        return std::wstring();
    out.resize(static_cast<size_t>(chars - 1));
    return out;
}

std::string winhttpError()
{
    const DWORD code = GetLastError();
    if (code == ERROR_WINHTTP_TIMEOUT)
        return "Open-Meteo request timed out";
    return "Open-Meteo request failed (WinHTTP " + std::to_string(static_cast<unsigned long>(code)) + ")";
}

#ifndef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
#define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#endif

struct InternetHandle {
    HINTERNET handle;
    InternetHandle()
        : handle(NULL)
    {
    }
    ~InternetHandle()
    {
        if (handle)
            WinHttpCloseHandle(handle);
    }
    InternetHandle(const InternetHandle&) = delete;
    InternetHandle& operator=(const InternetHandle&) = delete;
};

} // namespace

int openMeteoHttpGet(const std::string& url, std::string& body, std::string& error)
{
    const std::wstring wide = widen(url);
    if (wide.empty()) {
        error = "Open-Meteo URL is not valid";
        return -1;
    }

    // A length of -1 makes WinHttpCrackUrl point into wide instead of copying.
    URL_COMPONENTS parts;
    ZeroMemory(&parts, sizeof(parts));
    parts.dwStructSize = sizeof(parts);
    parts.dwSchemeLength = static_cast<DWORD>(-1);
    parts.dwHostNameLength = static_cast<DWORD>(-1);
    parts.dwUrlPathLength = static_cast<DWORD>(-1);
    parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(wide.c_str(), 0, 0, &parts)) {
        error = "Open-Meteo URL is not valid";
        return -1;
    }
    if (parts.nScheme != INTERNET_SCHEME_HTTPS && parts.nScheme != INTERNET_SCHEME_HTTP) {
        error = "Open-Meteo URL is not valid";
        return -1;
    }

    std::wstring object(parts.lpszUrlPath, parts.dwUrlPathLength);
    object.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
    if (object.empty())
        object = L"/";

    InternetHandle session;
    session.handle = WinHttpOpen(L"TheSkyX-OpenMeteo/1.0 (observatory plugin)",
        WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0);
    if (!session.handle) {
        error = winhttpError();
        return -1;
    }
    WinHttpSetTimeouts(session.handle, 12000, 12000, 12000, 20000);

    const std::wstring hostName(parts.lpszHostName, parts.dwHostNameLength);
    InternetHandle connection;
    connection.handle = WinHttpConnect(session.handle, hostName.c_str(), parts.nPort, 0);
    if (!connection.handle) {
        error = winhttpError();
        return -1;
    }

    const DWORD secure = (parts.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    InternetHandle request;
    request.handle = WinHttpOpenRequest(connection.handle,
        L"GET",
        object.c_str(),
        NULL,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        secure);
    if (!request.handle) {
        error = winhttpError();
        return -1;
    }

    const wchar_t* accept = L"Accept: application/json\r\n";
    if (!WinHttpSendRequest(request.handle, accept, static_cast<DWORD>(-1), WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
        || !WinHttpReceiveResponse(request.handle, NULL)) {
        error = winhttpError();
        return -1;
    }

    DWORD status = 0;
    DWORD statusSize = sizeof(status);
    if (!WinHttpQueryHeaders(request.handle,
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX,
            &status,
            &statusSize,
            WINHTTP_NO_HEADER_INDEX)) {
        error = winhttpError();
        return -1;
    }
    if (status != 200) {
        error = "Open-Meteo returned HTTP " + std::to_string(static_cast<unsigned long>(status));
        return -1;
    }

    std::string payload;
    for (;;) {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request.handle, &available)) {
            error = winhttpError();
            return -1;
        }
        if (available == 0)
            break;
        std::vector<char> chunk(available);
        DWORD read = 0;
        if (!WinHttpReadData(request.handle, &chunk[0], available, &read)) {
            error = winhttpError();
            return -1;
        }
        if (read > 0)
            payload.append(&chunk[0], &chunk[0] + read);
        if (payload.size() > 2u * 1024u * 1024u) {
            error = "Open-Meteo response is too large";
            return -1;
        }
    }
    if (payload.empty()) {
        error = "Open-Meteo returned an empty body";
        return -1;
    }

    body.swap(payload);
    error.clear();
    return 0;
}
