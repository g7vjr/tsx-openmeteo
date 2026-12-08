#include "openmeteo.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <sstream>

namespace {

bool isKeyChar(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
}

// Find "key" as a complete JSON object key, not a prefix of a longer name.
size_t findKey(const std::string& json, const char* key, size_t from)
{
    const std::string pattern = std::string("\"") + key + "\"";
    size_t pos = from;
    while ((pos = json.find(pattern, pos)) != std::string::npos) {
        const size_t after = pos + pattern.size();
        const bool longer = after < json.size() && isKeyChar(json[after]);
        if (!longer)
            return pos;
        pos = after;
    }
    return std::string::npos;
}

bool sliceCurrentObject(const std::string& json, std::string& object, std::string& error)
{
    const size_t key = findKey(json, "current", 0);
    if (key == std::string::npos) {
        error = "Open-Meteo response has no current conditions";
        return false;
    }
    const size_t open = json.find('{', key);
    if (open == std::string::npos) {
        error = "Open-Meteo current object is missing";
        return false;
    }

    bool inString = false;
    bool escape = false;
    int depth = 0;
    for (size_t i = open; i < json.size(); ++i) {
        const char c = json[i];
        if (inString) {
            if (escape)
                escape = false;
            else if (c == '\\')
                escape = true;
            else if (c == '"')
                inString = false;
            continue;
        }
        if (c == '"') {
            inString = true;
            continue;
        }
        if (c == '{')
            ++depth;
        else if (c == '}') {
            --depth;
            if (depth == 0) {
                object = json.substr(open, i - open + 1);
                return true;
            }
        }
    }
    error = "Open-Meteo current object is truncated";
    return false;
}

bool numberAfter(const std::string& json, size_t colon, double& out)
{
    size_t i = colon + 1;
    while (i < json.size() && (json[i] == ' ' || json[i] == '\t' || json[i] == '\n' || json[i] == '\r'))
        ++i;
    if (i + 4 <= json.size() && json.compare(i, 4, "null") == 0)
        return false;
    char* end = NULL;
    const double value = std::strtod(json.c_str() + i, &end);
    if (end == json.c_str() + i || !std::isfinite(value))
        return false;
    out = value;
    return true;
}

bool numberField(const std::string& object, const char* key, double& out)
{
    const size_t keyPos = findKey(object, key, 0);
    if (keyPos == std::string::npos)
        return false;
    const size_t colon = object.find(':', keyPos);
    if (colon == std::string::npos)
        return false;
    return numberAfter(object, colon, out);
}

bool stringField(const std::string& object, const char* key, std::string& out)
{
    const size_t keyPos = findKey(object, key, 0);
    if (keyPos == std::string::npos)
        return false;
    const size_t colon = object.find(':', keyPos);
    if (colon == std::string::npos)
        return false;
    const size_t open = object.find('"', colon + 1);
    if (open == std::string::npos)
        return false;
    std::string value;
    for (size_t i = open + 1; i < object.size(); ++i) {
        if (object[i] == '\\' && i + 1 < object.size()) {
            value.push_back(object[i + 1]);
            ++i;
            continue;
        }
        if (object[i] == '"') {
            out = value;
            return true;
        }
        value.push_back(object[i]);
    }
    return false;
}

} // namespace

double openMeteoLongitude(double theSkyLongitude, bool flipSign)
{
    double lon = flipSign ? -theSkyLongitude : theSkyLongitude;
    while (lon > 180.0)
        lon -= 360.0;
    while (lon < -180.0)
        lon += 360.0;
    return lon;
}

std::string openMeteoRequestUrl(double latitudeDeg, double longitudeDeg, double elevationMeters, bool hasElevation)
{
    char buf[512];
    if (hasElevation) {
        std::snprintf(buf, sizeof(buf),
            "https://api.open-meteo.com/v1/forecast?latitude=%.6f&longitude=%.6f&elevation=%.1f"
            "&current=temperature_2m,relative_humidity_2m,dew_point_2m,surface_pressure,wind_speed_10m,cloud_cover"
            "&wind_speed_unit=ms",
            latitudeDeg, longitudeDeg, elevationMeters);
    } else {
        std::snprintf(buf, sizeof(buf),
            "https://api.open-meteo.com/v1/forecast?latitude=%.6f&longitude=%.6f"
            "&current=temperature_2m,relative_humidity_2m,dew_point_2m,surface_pressure,wind_speed_10m,cloud_cover"
            "&wind_speed_unit=ms",
            latitudeDeg, longitudeDeg);
    }
    return std::string(buf);
}

double openMeteoDewPointC(double temperatureC, double humidityPercent)
{
    // Alduchov-Eskridge Magnus approximation. Humidity is clamped so log() stays defined.
    double rh = humidityPercent;
    if (rh < 1.0)
        rh = 1.0;
    if (rh > 100.0)
        rh = 100.0;
    const double a = 17.625;
    const double b = 243.04;
    const double gamma = std::log(rh / 100.0) + (a * temperatureC) / (b + temperatureC);
    return (b * gamma) / (a - gamma);
}

bool openMeteoParse(const std::string& json, OpenMeteoReading& reading, std::string& error)
{
    std::string current;
    if (!sliceCurrentObject(json, current, error))
        return false;

    OpenMeteoReading parsed;
    parsed.hasCloudCover = false;
    parsed.cloudCoverPercent = 0;
    if (!numberField(current, "temperature_2m", parsed.temperatureC)) {
        error = "Open-Meteo response has no temperature_2m";
        return false;
    }
    if (!numberField(current, "relative_humidity_2m", parsed.humidityPercent)) {
        error = "Open-Meteo response has no relative_humidity_2m";
        return false;
    }
    if (!numberField(current, "surface_pressure", parsed.surfacePressureHpa)) {
        error = "Open-Meteo response has no surface_pressure";
        return false;
    }
    if (!numberField(current, "wind_speed_10m", parsed.windSpeedMps)) {
        error = "Open-Meteo response has no wind_speed_10m";
        return false;
    }
    if (!stringField(current, "time", parsed.observedAtUtc) || parsed.observedAtUtc.empty()) {
        error = "Open-Meteo response has no observation time";
        return false;
    }
    if (numberField(current, "dew_point_2m", parsed.dewPointC)) {
        // keep the service value
    } else {
        parsed.dewPointC = openMeteoDewPointC(parsed.temperatureC, parsed.humidityPercent);
    }
    double cloud = 0;
    if (numberField(current, "cloud_cover", cloud)) {
        parsed.cloudCoverPercent = cloud;
        parsed.hasCloudCover = true;
    }
    reading = parsed;
    error.clear();
    return true;
}

OpenMeteoClient::OpenMeteoClient(OpenMeteoHttpGet httpGet)
    : m_httpGet(httpGet)
    , m_hasReading(false)
    , m_fetchedAt(0)
    , m_queryLat(0)
    , m_queryLon(0)
    , m_hasQuery(false)
{
    m_reading.temperatureC = 0;
    m_reading.humidityPercent = 0;
    m_reading.dewPointC = 0;
    m_reading.surfacePressureHpa = 0;
    m_reading.windSpeedMps = 0;
    m_reading.cloudCoverPercent = 0;
    m_reading.hasCloudCover = false;
}

int OpenMeteoClient::update(double latitudeDeg, double longitudeDeg, double elevationMeters, bool hasElevation, bool force, int maxAgeSeconds)
{
    if (!m_httpGet) {
        m_lastError = "No HTTP client";
        return -1;
    }
    const bool moved = m_hasQuery
        && (std::fabs(latitudeDeg - m_queryLat) > 0.01 || std::fabs(longitudeDeg - m_queryLon) > 0.01);
    if (!force && !moved && m_hasReading && ageSeconds() >= 0 && ageSeconds() < maxAgeSeconds)
        return 0;

    const std::string url = openMeteoRequestUrl(latitudeDeg, longitudeDeg, elevationMeters, hasElevation);
    m_lastUrl = url;
    std::string body;
    std::string error;
    const int httpRc = m_httpGet(url, body, error);
    if (httpRc != 0) {
        m_lastError = error.empty() ? "Open-Meteo request failed" : error;
        return httpRc;
    }
    OpenMeteoReading parsed;
    if (!openMeteoParse(body, parsed, error)) {
        m_lastError = error;
        return -1;
    }
    m_reading = parsed;
    m_hasReading = true;
    m_fetchedAt = static_cast<long>(std::time(NULL));
    m_queryLat = latitudeDeg;
    m_queryLon = longitudeDeg;
    m_hasQuery = true;
    m_lastError.clear();
    return 0;
}

void OpenMeteoClient::invalidate()
{
    m_hasReading = false;
    m_fetchedAt = 0;
    m_hasQuery = false;
}

bool OpenMeteoClient::hasReading() const
{
    return m_hasReading;
}

const OpenMeteoReading& OpenMeteoClient::reading() const
{
    return m_reading;
}

int OpenMeteoClient::ageSeconds() const
{
    if (!m_hasReading)
        return -1;
    const long now = static_cast<long>(std::time(NULL));
    const long age = now - m_fetchedAt;
    if (age < 0)
        return 0;
    if (age > 1000000)
        return 1000000;
    return static_cast<int>(age);
}

const std::string& OpenMeteoClient::lastError() const
{
    return m_lastError;
}

const std::string& OpenMeteoClient::lastUrl() const
{
    return m_lastUrl;
}
