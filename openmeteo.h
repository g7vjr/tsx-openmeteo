#ifndef OPENMETEO_H
#define OPENMETEO_H

#include <string>

// Forecast sample returned by Open-Meteo's current-conditions endpoint.
// surfacePressureHpa is station pressure, which is what TheSky's pointing
// math wants. cloudCoverPercent is for display only; the driver does not
// publish it as a cloud-sensor condition.
struct OpenMeteoReading {
    double temperatureC;
    double humidityPercent;
    double dewPointC;
    double surfacePressureHpa;
    double windSpeedMps;
    double cloudCoverPercent;
    bool hasCloudCover;
    std::string observedAtUtc;
};

// TheSky's longitude follows "time zone ≈ longitude / 15", so west is
// negative. flipSign is the settings escape hatch when a site comes out mirrored.
double openMeteoLongitude(double theSkyLongitude, bool flipSign);

// elevationMeters is omitted from the request when hasElevation is false.
std::string openMeteoRequestUrl(double latitudeDeg, double longitudeDeg, double elevationMeters, bool hasElevation);

// Magnus dew point. Used when the response has temperature and humidity but no dew_point_2m.
double openMeteoDewPointC(double temperatureC, double humidityPercent);

// Parse a /v1/forecast JSON body. On failure, error is a short reason and the reading is untouched.
bool openMeteoParse(const std::string& json, OpenMeteoReading& reading, std::string& error);

typedef int (*OpenMeteoHttpGet)(const std::string& url, std::string& body, std::string& error);

// Holds the last good sample and refreshes it through the supplied HTTP function.
class OpenMeteoClient {
public:
    explicit OpenMeteoClient(OpenMeteoHttpGet httpGet);

    // Fetches when force is set or the last good sample is older than maxAgeSeconds.
    // Returns 0 on a usable sample (including a still-fresh cache). On failure the
    // previous sample is kept and lastError() explains the new failure.
    int update(double latitudeDeg, double longitudeDeg, double elevationMeters, bool hasElevation, bool force, int maxAgeSeconds);

    void invalidate();
    bool hasReading() const;
    const OpenMeteoReading& reading() const;
    // Seconds since the last successful fetch. -1 when there has never been one.
    int ageSeconds() const;
    const std::string& lastError() const;
    const std::string& lastUrl() const;

private:
    OpenMeteoHttpGet m_httpGet;
    OpenMeteoReading m_reading;
    bool m_hasReading;
    long m_fetchedAt;
    double m_queryLat;
    double m_queryLon;
    bool m_hasQuery;
    std::string m_lastError;
    std::string m_lastUrl;
};

#endif
