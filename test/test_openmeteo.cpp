#include "../openmeteo.h"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace {

int g_failures = 0;

void expect(bool ok, const std::string& name)
{
    if (ok) {
        std::cout << "ok  " << name << "\n";
        return;
    }
    std::cout << "FAIL " << name << "\n";
    ++g_failures;
}

std::string readFile(const std::string& path)
{
    std::ifstream in(path.c_str());
    std::ostringstream buf;
    buf << in.rdbuf();
    return buf.str();
}

int g_httpCalls = 0;
std::string g_httpBody;
int stubHttp(const std::string& url, std::string& body, std::string& error)
{
    ++g_httpCalls;
    if (url.find("wind_speed_unit=ms") == std::string::npos || url.find("surface_pressure") == std::string::npos) {
        error = "unexpected url " + url;
        return -1;
    }
    body = g_httpBody;
    error.clear();
    return 0;
}

} // namespace

int main()
{
    const std::string json = readFile("testdata/london.json");
    expect(json.find("temperature_2m") != std::string::npos, "fixture loads");

    OpenMeteoReading reading;
    std::string error;
    expect(openMeteoParse(json, reading, error), "parse london sample: " + error);
    expect(std::fabs(reading.temperatureC - 9.4) < 0.01, "temperature 9.4 C");
    expect(std::fabs(reading.humidityPercent - 70.0) < 0.01, "humidity 70");
    expect(std::fabs(reading.dewPointC - 4.2) < 0.01, "dew point from the service");
    expect(std::fabs(reading.surfacePressureHpa - 1032.3) < 0.01, "station pressure 1032.3 hPa");
    expect(std::fabs(reading.windSpeedMps - 2.8) < 0.01, "wind 2.8 m/s");
    expect(reading.hasCloudCover && std::fabs(reading.cloudCoverPercent - 99.0) < 0.01, "cloud cover kept for display");
    expect(reading.observedAtUtc == "2026-12-08T13:45", "observation time");

    const double computed = openMeteoDewPointC(9.4, 70.0);
    expect(std::fabs(computed - 4.2) < 0.05, "computed dew point matches Open-Meteo");

    const std::string noDew = json.substr(0, json.find("\"dew_point_2m\"")) + json.substr(json.find("\"surface_pressure\""));
    OpenMeteoReading fallback;
    expect(openMeteoParse(noDew, fallback, error), "parse without dew_point_2m");
    expect(std::fabs(fallback.dewPointC - 4.2) < 0.05, "fallback dew point");

    OpenMeteoReading ignored;
    expect(!openMeteoParse("{\"current_units\":{\"temperature_2m\":\"C\"}}", ignored, error), "units block is not a sample");
    expect(!openMeteoParse("{\"current\":{\"relative_humidity_2m\":70}}", ignored, error), "missing temperature fails");

    expect(std::fabs(openMeteoLongitude(-0.12, false) - (-0.12)) < 1e-9, "west longitude stays negative");
    expect(std::fabs(openMeteoLongitude(0.12, true) - (-0.12)) < 1e-9, "flip changes the sign");
    expect(std::fabs(openMeteoLongitude(190.0, false) - (-170.0)) < 1e-9, "longitude folds into range");

    const std::string url = openMeteoRequestUrl(51.5, -0.12, 11.0, true);
    expect(url.find("latitude=51.500000") != std::string::npos, "url latitude");
    expect(url.find("longitude=-0.120000") != std::string::npos, "url longitude");
    expect(url.find("elevation=11.0") != std::string::npos, "url elevation");
    expect(url.find("wind_speed_unit=ms") != std::string::npos, "wind requested in m/s");
    expect(url.find("surface_pressure") != std::string::npos, "station pressure requested");

    g_httpBody = json;
    g_httpCalls = 0;
    OpenMeteoClient client(stubHttp);
    expect(client.update(51.5, -0.12, 11.0, true, true, 600) == 0, "client fetch");
    expect(g_httpCalls == 1, "first update hits the network");
    expect(client.update(51.5, -0.12, 11.0, true, false, 600) == 0, "cached update");
    expect(g_httpCalls == 1, "fresh cache skips the network");
    expect(client.update(51.5, -0.12, 11.0, true, true, 600) == 0, "forced refresh");
    expect(g_httpCalls == 2, "forced refresh fetches again");
    expect(std::fabs(client.reading().temperatureC - 9.4) < 0.01, "client keeps the sample");
    expect(client.update(52.0, -0.12, 11.0, true, false, 600) == 0, "moved site refetches");
    expect(g_httpCalls == 3, "a site change is not served from the previous cache");

    if (g_failures) {
        std::cout << g_failures << " failed\n";
        return 1;
    }
    std::cout << "all passed\n";
    return 0;
}
