#include "x2weatherstation.h"

#include "../../licensedinterfaces/basiciniutilinterface.h"
#include "../../licensedinterfaces/basicstringinterface.h"

#include <cmath>
#include <cstring>
#include <sstream>

namespace {

std::string trimNumber(double value, int decimals)
{
    std::ostringstream out;
    out.setf(std::ios::fixed);
    out.precision(decimals);
    out << value;
    return out.str();
}

} // namespace

X2WeatherStation::X2WeatherStation(const char* /*pszDisplayName*/,
    const int& nInstanceIndex,
    SerXInterface* pSerXIn,
    TheSkyXFacadeForDriversInterface* pTheSkyXIn,
    SleeperInterface* pSleeperIn,
    BasicIniUtilInterface* pIniUtilIn,
    LoggerInterface* pLoggerIn,
    MutexInterface* pIOMutexIn,
    TickCountInterface* pTickCountIn)
    : m_pSerX(pSerXIn)
    , m_pTheSkyX(pTheSkyXIn)
    , m_pSleeper(pSleeperIn)
    , m_pIniUtil(pIniUtilIn)
    , m_pLogger(pLoggerIn)
    , m_pIOMutex(pIOMutexIn)
    , m_pTickCount(pTickCountIn)
    , m_nInstanceIndex(nInstanceIndex)
    , m_bLinked(false)
    , m_bUiEnabled(false)
    , m_flipLongitude(false)
    , m_client(openMeteoHttpGet)
{
    if (m_pIniUtil)
        m_flipLongitude = m_pIniUtil->readInt(OPENMETEO_PARENT_KEY, OPENMETEO_CHILD_FLIP, 0) != 0;
}

X2WeatherStation::~X2WeatherStation()
{
    // The X2 examples take ownership of the tool objects TheSky passes in.
    if (m_pSerX)
        delete m_pSerX;
    if (m_pTheSkyX)
        delete m_pTheSkyX;
    if (m_pSleeper)
        delete m_pSleeper;
    if (m_pIniUtil)
        delete m_pIniUtil;
    if (m_pLogger)
        delete m_pLogger;
    if (m_pIOMutex)
        delete m_pIOMutex;
}

void X2WeatherStation::log(const std::string& line) const
{
    if (m_pLogger)
        m_pLogger->out(line.c_str());
}

int X2WeatherStation::queryAbstraction(const char* pszName, void** ppVal)
{
    *ppVal = NULL;
    if (!pszName)
        return SB_OK;

    if (!strcmp(pszName, LinkInterface_Name))
        *ppVal = static_cast<LinkInterface*>(this);
    else if (!strcmp(pszName, WeatherStationDataInterface_Name))
        *ppVal = static_cast<WeatherStationDataInterface*>(this);
    else if (!strcmp(pszName, ModalSettingsDialogInterface_Name))
        *ppVal = static_cast<ModalSettingsDialogInterface*>(this);
    else if (!strcmp(pszName, X2GUIEventInterface_Name))
        *ppVal = static_cast<X2GUIEventInterface*>(this);
    else if (!strcmp(pszName, DriverInfoInterface_Name))
        *ppVal = static_cast<DriverInfoInterface*>(this);
    else if (!strcmp(pszName, HardwareInfoInterface_Name))
        *ppVal = static_cast<HardwareInfoInterface*>(this);

    return SB_OK;
}

void X2WeatherStation::driverInfoDetailedInfo(BasicStringInterface& str) const
{
    str = "Open-Meteo virtual weather station. Weather data by Open-Meteo.com, CC BY 4.0. "
          "Reports forecast air temperature, humidity, dew point, station pressure and wind. "
          "It does not report sky temperature, rain or a roof-close decision.";
}

double X2WeatherStation::driverInfoVersion(void) const
{
    return OPENMETEO_PLUGIN_VERSION;
}

void X2WeatherStation::deviceInfoNameShort(BasicStringInterface& str) const
{
    str = "Open-Meteo";
}

void X2WeatherStation::deviceInfoNameLong(BasicStringInterface& str) const
{
    str = "Open-Meteo virtual station";
}

void X2WeatherStation::deviceInfoDetailedDescription(BasicStringInterface& str) const
{
    str = "Internet forecast for TheSky's observing site. Weather data by Open-Meteo.com.";
}

void X2WeatherStation::deviceInfoFirmwareVersion(BasicStringInterface& str)
{
    if (!m_bLinked || !m_client.hasReading()) {
        str = "n/a";
        return;
    }
    std::string stamp = "obs ";
    stamp += m_client.reading().observedAtUtc;
    stamp += " UTC";
    str = stamp.c_str();
}

void X2WeatherStation::deviceInfoModel(BasicStringInterface& str)
{
    str = "Virtual Station";
}

int X2WeatherStation::readSite(double& latitude, double& longitude, double& elevation, bool& hasElevation, std::string& error) const
{
    if (!m_pTheSkyX) {
        error = "TheSky did not provide a site";
        return ERR_POINTER;
    }
    const int build = m_pTheSkyX->build();
    if (build > 0 && build < OPENMETEO_MIN_BUILD) {
        error = "TheSky build is older than 13488, which is required for a weather station driver";
        return ERR_CMDFAILED;
    }

    latitude = m_pTheSkyX->latitude();
    longitude = openMeteoLongitude(m_pTheSkyX->longitude(), m_flipLongitude);
    elevation = m_pTheSkyX->elevation();
    hasElevation = std::isfinite(elevation) && elevation >= -500.0 && elevation <= 9000.0;

    if (!std::isfinite(latitude) || latitude < -90.0 || latitude > 90.0 || !std::isfinite(longitude)) {
        error = "TheSky's latitude or longitude is not usable. Set the site under Input > Location.";
        return ERR_CMDFAILED;
    }
    if (latitude == 0.0 && longitude == 0.0) {
        error = "TheSky's site is 0 N, 0 E. Set the observatory under Input > Location, then connect again.";
        return ERR_CMDFAILED;
    }
    return SB_OK;
}

int X2WeatherStation::refresh(bool force)
{
    double latitude = 0;
    double longitude = 0;
    double elevation = 0;
    bool hasElevation = false;
    std::string error;
    const int siteRc = readSite(latitude, longitude, elevation, hasElevation, error);
    if (siteRc != SB_OK) {
        log(std::string("Open-Meteo: ") + error);
        return siteRc;
    }
    const int rc = m_client.update(latitude, longitude, elevation, hasElevation, force, OPENMETEO_REFRESH_SECONDS);
    if (rc != 0)
        log(std::string("Open-Meteo: ") + m_client.lastError());
    return rc == 0 ? SB_OK : ERR_INTERNETSETTINGS;
}

int X2WeatherStation::establishLink(void)
{
    X2MutexLocker lock(m_pIOMutex);
    const int rc = refresh(true);
    if (rc != SB_OK || !m_client.hasReading()) {
        m_bLinked = false;
        return rc == SB_OK ? ERR_INTERNETSETTINGS : rc;
    }
    m_bLinked = true;
    const OpenMeteoReading& sample = m_client.reading();
    std::ostringstream line;
    line.setf(std::ios::fixed);
    line.precision(1);
    line << "Open-Meteo connected: " << sample.temperatureC << " C, "
         << sample.surfacePressureHpa << " hPa, wind " << sample.windSpeedMps << " m/s";
    log(line.str());
    return SB_OK;
}

int X2WeatherStation::terminateLink(void)
{
    X2MutexLocker lock(m_pIOMutex);
    m_bLinked = false;
    return SB_OK;
}

bool X2WeatherStation::isLinked(void) const
{
    return m_bLinked;
}

WeatherStationDataInterface::x2WindSpeedUnit X2WeatherStation::windSpeedUnit()
{
    return WeatherStationDataInterface::x2WindSpeedUnit::windSpeedMps;
}

int X2WeatherStation::weatherStationData(
    double& /*dSkyTemp*/,
    double& dAmbTemp,
    double& /*dSenT*/,
    double& dWind,
    int& nPercentHumidity,
    double& dDewPointTemp,
    int& /*nRainHeaterPercentPower*/,
    int& /*nRainFlag*/,
    int& /*nWetFlag*/,
    int& /*nSecondsSinceGoodData*/,
    double& /*dVBNow*/,
    double& dBarometricPressure,
    WeatherStationDataInterface::x2CloudCond& /*cloudCondition*/,
    WeatherStationDataInterface::x2WindCond& /*windCondition*/,
    WeatherStationDataInterface::x2RainCond& /*rainCondition*/,
    WeatherStationDataInterface::x2DayCond& /*daylightCondition*/,
    int& /*nRoofCloseThisCycle*/)
{
    if (!m_bLinked)
        return ERR_NOLINK;

    X2MutexLocker lock(m_pIOMutex);
    refresh(false);
    if (!m_client.hasReading())
        return ERR_NORESPONSE;
    if (m_client.ageSeconds() > OPENMETEO_MAX_STALE_SECONDS)
        return ERR_NORESPONSE;

    const OpenMeteoReading& sample = m_client.reading();
    dAmbTemp = sample.temperatureC;
    dWind = sample.windSpeedMps;
    int humidity = static_cast<int>(sample.humidityPercent + 0.5);
    if (humidity < 0)
        humidity = 0;
    if (humidity > 100)
        humidity = 100;
    nPercentHumidity = humidity;
    dDewPointTemp = sample.dewPointC;
    dBarometricPressure = sample.surfacePressureHpa;
    // Sky temperature, rain, wet, cloud, wind and daylight conditions are left
    // as TheSky initialised them, so this station has no safety sensors.
    return SB_OK;
}

std::string X2WeatherStation::formatFixed(double value, int decimals)
{
    return trimNumber(value, decimals);
}

std::string X2WeatherStation::formatSite(double latitude, double longitude, double elevation, bool hasElevation)
{
    std::ostringstream out;
    out.setf(std::ios::fixed);
    out.precision(4);
    out << std::fabs(latitude) << (latitude >= 0 ? " N, " : " S, ");
    out << std::fabs(longitude) << (longitude >= 0 ? " E" : " W");
    if (hasElevation) {
        out.precision(0);
        out << ", " << elevation << " m";
    }
    return out.str();
}

void X2WeatherStation::fillLabels(X2GUIExchangeInterface* dx) const
{
    double latitude = 0;
    double longitude = 0;
    double elevation = 0;
    bool hasElevation = false;
    std::string siteError;
    if (readSite(latitude, longitude, elevation, hasElevation, siteError) == SB_OK)
        dx->setText("siteValue", formatSite(latitude, longitude, elevation, hasElevation).c_str());
    else
        dx->setText("siteValue", siteError.c_str());

    if (!m_client.hasReading()) {
        dx->setText("ambientTemp", "--");
        dx->setText("humidity", "--");
        dx->setText("dewPoint", "--");
        dx->setText("pressure", "--");
        dx->setText("windSpeed", "--");
        dx->setText("cloudCover", "--");
        dx->setText("observedAt", "No sample yet");
        dx->setText("statusLine", m_client.lastError().empty() ? "Not connected" : m_client.lastError().c_str());
        return;
    }

    const OpenMeteoReading& sample = m_client.reading();
    dx->setText("ambientTemp", (formatFixed(sample.temperatureC, 1) + " C").c_str());
    dx->setText("humidity", (formatFixed(sample.humidityPercent, 0) + " %").c_str());
    dx->setText("dewPoint", (formatFixed(sample.dewPointC, 1) + " C").c_str());
    dx->setText("pressure", (formatFixed(sample.surfacePressureHpa, 1) + " hPa").c_str());
    dx->setText("windSpeed", (formatFixed(sample.windSpeedMps, 1) + " m/s").c_str());
    if (sample.hasCloudCover)
        dx->setText("cloudCover", (formatFixed(sample.cloudCoverPercent, 0) + " % (not sent to TheSky)").c_str());
    else
        dx->setText("cloudCover", "n/a");

    std::ostringstream when;
    when << sample.observedAtUtc << " UTC, fetched " << m_client.ageSeconds() << " s ago";
    dx->setText("observedAt", when.str().c_str());
    if (m_client.lastError().empty())
        dx->setText("statusLine", "Weather data by Open-Meteo.com");
    else
        dx->setText("statusLine", ("Last refresh failed: " + m_client.lastError()).c_str());
}

int X2WeatherStation::execModalSettingsDialog()
{
    m_bUiEnabled = false;
    const bool flipAtOpen = m_flipLongitude;

    X2ModalUIUtil uiutil(this, m_pTheSkyX);
    X2GUIInterface* ui = uiutil.X2UI();
    if (!ui)
        return ERR_POINTER;

    const int loaded = ui->loadUserInterface("OpenMeteo.ui", deviceType(), m_nInstanceIndex);
    if (loaded)
        return loaded;

    X2GUIExchangeInterface* dx = uiutil.X2DX();
    if (!dx)
        return ERR_POINTER;

    {
        X2MutexLocker lock(m_pIOMutex);
        dx->setChecked("flipLongitude", m_flipLongitude ? 1 : 0);
        fillLabels(dx);
    }
    m_bUiEnabled = true;

    bool pressedOk = false;
    const int execRc = ui->exec(pressedOk);
    m_bUiEnabled = false;
    if (execRc)
        return execRc;

    if (!pressedOk) {
        X2MutexLocker lock(m_pIOMutex);
        m_flipLongitude = flipAtOpen;
        return SB_OK;
    }

    X2MutexLocker lock(m_pIOMutex);
    const bool flipped = dx->isChecked("flipLongitude") != 0;
    if (flipped != m_flipLongitude)
        m_client.invalidate();
    m_flipLongitude = flipped;
    if (m_pIniUtil)
        m_pIniUtil->writeInt(OPENMETEO_PARENT_KEY, OPENMETEO_CHILD_FLIP, m_flipLongitude ? 1 : 0);
    return SB_OK;
}

void X2WeatherStation::uiEvent(X2GUIExchangeInterface* uiex, const char* pszEvent)
{
    if (!m_bUiEnabled || !uiex || !pszEvent)
        return;

    if (!strcmp(pszEvent, "on_timer")) {
        X2MutexLocker lock(m_pIOMutex);
        fillLabels(uiex);
        return;
    }

    if (!strcmp(pszEvent, "on_pushButton_clicked")) {
        X2MutexLocker lock(m_pIOMutex);
        m_flipLongitude = uiex->isChecked("flipLongitude") != 0;
        const int rc = refresh(true);
        fillLabels(uiex);
        if (rc != SB_OK)
            uiex->messageBox("Open-Meteo", m_client.lastError().empty() ? "Refresh failed" : m_client.lastError().c_str());
    }
}
