#ifndef X2_OPENMETEO_WEATHERSTATION_H
#define X2_OPENMETEO_WEATHERSTATION_H

// This file is compiled as part of the X2 examples tree. TheSky's headers use
// paths relative to a plugin that lives two levels below the examples root,
// for example <x2-examples>/weatherplugins/OpenMeteo/.

// The X2 examples include weatherstationdriverinterface.h from the sample
// weather plugin, but that header is not in the download. The published
// weather API is WeatherStationDataInterface, on the same driver bases as
// DomeDriverInterface.
#include <cstddef>
#include "../../licensedinterfaces/driverrootinterface.h"
#include "../../licensedinterfaces/linkinterface.h"
#include "../../licensedinterfaces/deviceinfointerface.h"
#include "../../licensedinterfaces/driverinfointerface.h"
#include "../../licensedinterfaces/weatherstationdatainterface.h"
#include "../../licensedinterfaces/modalsettingsdialoginterface.h"
#include "../../licensedinterfaces/x2guiinterface.h"
#include "../../licensedinterfaces/loggerinterface.h"
#include "../../licensedinterfaces/serxinterface.h"
#include "../../licensedinterfaces/sleeperinterface.h"
#include "../../licensedinterfaces/mutexinterface.h"
#include "../../licensedinterfaces/tickcountinterface.h"
#include "../../licensedinterfaces/sberrorx.h"

#include "openmeteo.h"
#include "openmeteo_fetch.h"

#define OPENMETEO_PARENT_KEY "OpenMeteo"
#define OPENMETEO_CHILD_FLIP "FlipLongitude"
#define OPENMETEO_PLUGIN_VERSION 1.0
#define OPENMETEO_MIN_BUILD 13488
#define OPENMETEO_REFRESH_SECONDS 600
#define OPENMETEO_MAX_STALE_SECONDS (3 * 60 * 60)

class SerXInterface;
class TheSkyXFacadeForDriversInterface;
class SleeperInterface;
class LoggerInterface;
class MutexInterface;
class BasicIniUtilInterface;
class TickCountInterface;

class X2WeatherStation : public DriverRootInterface,
                         public LinkInterface,
                         public HardwareInfoInterface,
                         public DriverInfoInterface,
                         public WeatherStationDataInterface,
                         public ModalSettingsDialogInterface,
                         public X2GUIEventInterface {
public:
    X2WeatherStation(const char* pszDisplayName,
        const int& nInstanceIndex,
        SerXInterface* pSerXIn,
        TheSkyXFacadeForDriversInterface* pTheSkyXIn,
        SleeperInterface* pSleeperIn,
        BasicIniUtilInterface* pIniUtilIn,
        LoggerInterface* pLoggerIn,
        MutexInterface* pIOMutexIn,
        TickCountInterface* pTickCountIn);
    ~X2WeatherStation();

    virtual DriverRootInterface::DeviceType deviceType(void) { return DriverRootInterface::DT_WEATHER; }
    virtual int queryAbstraction(const char* pszName, void** ppVal);

    virtual void driverInfoDetailedInfo(BasicStringInterface& str) const;
    virtual double driverInfoVersion(void) const;

    virtual void deviceInfoNameShort(BasicStringInterface& str) const;
    virtual void deviceInfoNameLong(BasicStringInterface& str) const;
    virtual void deviceInfoDetailedDescription(BasicStringInterface& str) const;
    virtual void deviceInfoFirmwareVersion(BasicStringInterface& str);
    virtual void deviceInfoModel(BasicStringInterface& str);

    virtual int establishLink(void);
    virtual int terminateLink(void);
    virtual bool isLinked(void) const;

    virtual bool temperatureIsInDegreesC() { return true; }
    virtual WeatherStationDataInterface::x2WindSpeedUnit windSpeedUnit();

    virtual int weatherStationData(
        double& dSkyTemp,
        double& dAmbTemp,
        double& dSenT,
        double& dWind,
        int& nPercentHumidity,
        double& dDewPointTemp,
        int& nRainHeaterPercentPower,
        int& nRainFlag,
        int& nWetFlag,
        int& nSecondsSinceGoodData,
        double& dVBNow,
        double& dBarometricPressure,
        WeatherStationDataInterface::x2CloudCond& cloudCondition,
        WeatherStationDataInterface::x2WindCond& windCondition,
        WeatherStationDataInterface::x2RainCond& rainCondition,
        WeatherStationDataInterface::x2DayCond& daylightCondition,
        int& nRoofCloseThisCycle);

    virtual int initModalSettingsDialog(void) { return 0; }
    virtual int execModalSettingsDialog(void);
    virtual void uiEvent(X2GUIExchangeInterface* uiex, const char* pszEvent);

private:
    SerXInterface* m_pSerX;
    TheSkyXFacadeForDriversInterface* m_pTheSkyX;
    SleeperInterface* m_pSleeper;
    BasicIniUtilInterface* m_pIniUtil;
    LoggerInterface* m_pLogger;
    mutable MutexInterface* m_pIOMutex;
    TickCountInterface* m_pTickCount;

    int m_nInstanceIndex;
    bool m_bLinked;
    bool m_bUiEnabled;
    bool m_flipLongitude;
    OpenMeteoClient m_client;

    void log(const std::string& line) const;
    int readSite(double& latitude, double& longitude, double& elevation, bool& hasElevation, std::string& error) const;
    int refresh(bool force);
    void fillLabels(X2GUIExchangeInterface* dx) const;
    static std::string formatSite(double latitude, double longitude, double elevation, bool hasElevation);
    static std::string formatFixed(double value, int decimals);
};

#endif
