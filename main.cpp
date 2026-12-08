#include "main.h"

extern "C" PlugInExport int sbPlugInName2(BasicStringInterface& str)
{
    str = "Open-Meteo virtual weather station";
    return 0;
}

extern "C" PlugInExport int sbPlugInFactory2(const char* pszDisplayName,
    const int& nInstanceIndex,
    SerXInterface* pSerXIn,
    TheSkyXFacadeForDriversInterface* pTheSkyXIn,
    SleeperInterface* pSleeperIn,
    BasicIniUtilInterface* pIniUtilIn,
    LoggerInterface* pLoggerIn,
    MutexInterface* pIOMutexIn,
    TickCountInterface* pTickCountIn,
    void** ppObjectOut)
{
    *ppObjectOut = new X2WeatherStation(pszDisplayName,
        nInstanceIndex,
        pSerXIn,
        pTheSkyXIn,
        pSleeperIn,
        pIniUtilIn,
        pLoggerIn,
        pIOMutexIn,
        pTickCountIn);
    return 0;
}
