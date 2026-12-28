/// @file      RunTime.cpp
/// @brief     
/// @details   ~
/// @author    axel
/// @date      26.11.2025
/// @copyright 版权所有 (C) 2025-present, ast项目.

/// ast项目（https://github.com/space-ast/ast）
/// 本项目基于 Apache 2.0 开源许可证分发。
/// 您可在遵守许可证条款的前提下使用、修改和分发本软件。
/// 许可证全文请见：
/// 
///    http://www.apache.org/licenses/LICENSE-2.0
/// 
/// 重要须知：
/// 软件按“现有状态”提供，无任何明示或暗示的担保条件。
/// 除非法律要求或书面同意，作者与贡献者不承担任何责任。
/// 使用本软件所产生的风险，需由您自行承担。
 
 
#include "RunTime.hpp"
#include "DataContext.hpp"
#include "AstUtil/FileSystem.hpp"
#include "AstUtil/Logger.hpp"
#include "AstUtil/StartupConfig.hpp"
#include "AstCore/DataDownloader.hpp"
#include "AstCore/TimePoint.hpp"
#include "AstCore/FundamentalArguments.hpp"
#include "AstCore/GlobalContext.hpp"
#include "AstCore/SpiceAPI.hpp"
#include "AstCore/TimeSystem.hpp"
#include "AstCore/OrbitElement.hpp"
#include "AstCore/JplSpk.hpp"
#include "AstCore/JplDe.hpp"
#include "AstUtil/DAFParser.hpp"
#include "AstUtil/PluginRegistry.hpp"
#include "AstMath/MathOperator.hpp"
#include "RunTimeData.hpp"
#include "RunTimeSolarSystem.hpp"
#include <assert.h>


AST_NAMESPACE_BEGIN




// 线程本地存储的当前全局上下文指针
A_THREAD_LOCAL DataContext* t_currentDataContext = nullptr;
std::unique_ptr<DataContext> g_defaultDataContext = nullptr;
static GlobalContext s_globalContext;

GlobalContext *aGlobalContext_Get()
{
    return &s_globalContext;
}

IAUXYS* aGlobalContext_GetIAUXYS()
{
    return s_globalContext.iauXYS();
}


errc_t LeapSecond::loadDefault()
{
    fs::path datafile = fs::path(aDataDirGet()) / AST_DEFAULT_FILE_LEAPSECOND;
    errc_t err = this->load(datafile.string().c_str());
    if (err)
    {
        datafile = aGetConfigValue("LSK_FILE").toString();
        err = this->load(datafile.string().c_str());
        if(err)
        {
            // 加载失败也没关系，程序有内置的闰秒数据
            aWarning(_("从默认数据文件加载闰秒失败：'%s'"), datafile.string().c_str());
        }
    }
    return err;
}

errc_t JplDe::openDefault()
{
    fs::path datafile = fs::path(aDataDirGet()) / AST_DEFAULT_FILE_JPLDE;

    errc_t err = this->open(datafile.string().c_str());
    if(err)
    {
        datafile = fs::path(aGetConfigValue("JPLDE_FILE").toString());
        err = this->open(datafile.string().c_str());
        if (err)
        {
            aWarning(_("从默认数据文件加载 JPL DE 星历失败：'%s'"), datafile.string().c_str());
        }
    }
    
    return err;
}

errc_t EOP::loadDefault()
{
    fs::path filepath = fs::path(aDataDirGet()) / AST_DEFAULT_FILE_EOP;
    errc_t err = load(filepath.string());
    if (err)
    {
        aWarning(_("从默认数据文件加载 EOP 失败：'%s'"), filepath.string().c_str());
    }
    return err;
}

errc_t SpaceWeather::loadDefault()
{
    fs::path filepath = fs::path(aDataDirGet()) / AST_DEFAULT_FILE_SPACEWEATHER;
    errc_t err = load(filepath.string());
    if (err)
    {
        aWarning(_("从默认数据文件加载空间天气失败：'%s'"), filepath.string().c_str());
    }
    return err;
}

errc_t IAUXYS::loadDefault()
{
    fs::path filepathX = fs::path(aDataDirGet()) / AST_DEFAULT_FILE_IAUX;
    fs::path filepathY = fs::path(aDataDirGet()) / AST_DEFAULT_FILE_IAUY;
    fs::path filepathS = fs::path(aDataDirGet()) / AST_DEFAULT_FILE_IAUS;
    errc_t err = load(filepathX.string(), filepathY.string(), filepathS.string());
    if (err)
    {
        aWarning(_("从默认数据文件加载 IAU-XYS 系数失败：'%s'"), filepathX.string().c_str());
    }
    return err;
}


errc_t IAUXYSPrecomputed::loadDefault()
{
    fs::path filepath = fs::path(aDataDirGet()) / AST_DEFAULT_FILE_IAUXYS_PRECOMPUTED;
    errc_t err = load(filepath.string());
    if (err)
    {
        aWarning(_("从默认数据文件加载预计算的 IAU-XYS 数据失败：'%s'"), filepath.string().c_str());
    }
    return err;
}


errc_t SolarSystem::loadDefault()
{
    std::string dirpath = SolarSystem::defaultSolarSystemDir();
    errc_t err = load(dirpath);
    if (err)
    {
        aWarning(_("从默认数据目录加载太阳系失败：'%s'"), dirpath.c_str());
    }
    return err;
}

std::string SolarSystem::defaultSolarSystemDir()
{
    return fs::path(aDataDirGet()) / AST_DEFAULT_DIR_SOLARSYSTEM;
}


static errc_t loadSPK(const std::vector<std::string>& spkFiles)
{
    errc_t rc = 0;
    for(const auto& filepath : spkFiles)
    {
        // 与 BodyEphemerisSPK::openSPKFile 保持一致：加载前先校验文件是合法的 SPK，
        // 避免损坏/非 SPK 内核走到 CSPICE furnsh 时才报晦涩错误。
        if(!aIsValidSPKFile(filepath))
        {
            aError(_("无效的 SPK 星历文件 '%s'"), filepath.c_str());
            rc |= eErrorInvalidFile;
            continue;
        }
        rc |= SpiceAPI::Instance()->furnsh(filepath.c_str());
    }
    return rc;
}

static fs::path aRelPathToAbs(const fs::path& relpath, const fs::path& basedir)
{
    if(!relpath.empty() && relpath.string()[0] == '.')
    {
        return basedir / relpath;
    }
    return relpath;
}


std::string aGetDefaultSPKDir()
{
    return aDataDirGet() + "/kernels/spk/";
}

void _aGetInitalizeConfig_FromContextConfig(DataContext* context, InitalizeConfig& initalizeConfig)
{
    auto config = context->config();
    fs::path configDir = std::string(config->dirpath());
    initalizeConfig.dataDir_ = aRelPathToAbs(config->getConfig("DATA_DIR").toString(), configDir);
    initalizeConfig.leapSecondFile_ = aRelPathToAbs(config->getConfig("LSK_FILE").toString(), configDir);
    initalizeConfig.jplDeFile_ = aRelPathToAbs(config->getConfig("JPLDE_FILE").toString(), configDir);
    initalizeConfig.eopFile_ = aRelPathToAbs(config->getConfig("EOP_FILE").toString(), configDir);
    initalizeConfig.spaceWeatherFile_ = aRelPathToAbs(config->getConfig("SPACEWEATHER_FILE").toString(), configDir);
    initalizeConfig.iauxFile_ = aRelPathToAbs(config->getConfig("IAUX_FILE").toString(), configDir);
    initalizeConfig.iauyFile_ = aRelPathToAbs(config->getConfig("IAUY_FILE").toString(), configDir);
    initalizeConfig.iausFile_ = aRelPathToAbs(config->getConfig("IAUS_FILE").toString(), configDir);
    initalizeConfig.iauXYSPrecomputedFile_ = aRelPathToAbs(config->getConfig("IAUXYS_PRECOMPUTED_FILE").toString(), configDir);
    initalizeConfig.solarSystemDir_ = aRelPathToAbs(config->getConfig("SOLARSYSTEM_DIR").toString(), configDir);
    initalizeConfig.spkFiles_ = config->getStringVector("SPK_FILES");
    for (auto& spk : initalizeConfig.spkFiles_)
    {
        spk = aRelPathToAbs(spk, configDir);
    }
}

void _aGetInitalizeConfig_FromDefault(InitalizeConfig& initalizeConfig)
{
    std::string datadir = aDataDirGet();
    initalizeConfig.dataDir_ = datadir;
    initalizeConfig.leapSecondFile_ = fs::path(datadir) / AST_DEFAULT_FILE_LEAPSECOND;
    initalizeConfig.jplDeFile_ = fs::path(datadir) / AST_DEFAULT_FILE_JPLDE;
    initalizeConfig.eopFile_ = fs::path(datadir) / AST_DEFAULT_FILE_EOP;
    initalizeConfig.spaceWeatherFile_ = fs::path(datadir) / AST_DEFAULT_FILE_SPACEWEATHER;
    initalizeConfig.iauxFile_ = fs::path(datadir) / AST_DEFAULT_FILE_IAUX;
    initalizeConfig.iauyFile_ = fs::path(datadir) / AST_DEFAULT_FILE_IAUY;
    initalizeConfig.iausFile_ = fs::path(datadir) / AST_DEFAULT_FILE_IAUS;
    initalizeConfig.iauXYSPrecomputedFile_ = fs::path(datadir) / AST_DEFAULT_FILE_IAUXYS_PRECOMPUTED;
    initalizeConfig.solarSystemDir_ = SolarSystem::defaultSolarSystemDir();
    const std::string spkdir = aGetDefaultSPKDir();
    initalizeConfig.spkFiles_ = {
        spkdir + "/ceres.bsp",
        spkdir + "/jupiter.bsp",
        spkdir + "/mars.bsp",
        spkdir + "/neptune.bsp",
        spkdir + "/planets.bsp",
        spkdir + "/pluto.bsp",
        spkdir + "/saturn.bsp",
        spkdir + "/uranus.bsp",
    };
}

void _aGetInitalizeConfig(DataContext* context, InitalizeConfig& config)
{

    if(!aInitializeConfig(context))
    {
        return _aGetInitalizeConfig_FromContextConfig(context, config);
    }
    return _aGetInitalizeConfig_FromDefault(config);
}

void aGetInitalizeConfig(InitalizeConfig& config)
{
    auto context = aDataContext_GetCurrent();
    _aGetInitalizeConfig(context, config);
}

errc_t aInitializeByDefault(DataContext* context)
{
    errc_t err = 0;
    
    // init global context
    auto globalCxt = aGlobalContext_Get();
    if(!globalCxt->iauXYS()->isLoaded())
    {
        err |= globalCxt->iauXYS()->loadDefault();
    }
    
    // init thread local data context
    
    // spk 星历要在太阳系天体之前加载
    const std::string spkdir = aGetDefaultSPKDir();
    const std::vector<std::string> spkfiles = {
        spkdir + "/ceres.bsp",
        spkdir + "/jupiter.bsp",
        spkdir + "/mars.bsp",
        spkdir + "/neptune.bsp",
        spkdir + "/planets.bsp",
        spkdir + "/pluto.bsp",
        spkdir + "/saturn.bsp",
        spkdir + "/uranus.bsp",
    };
    err |= loadSPK(spkfiles);

    // 2027年5月20日，国际计量大会表决通过的决议，从该日开始不再人为增减闰秒
    // 故这里直接使用硬编码的闰秒数据，不需要从文件加载数据
    // err |= context->leapSecond()->loadDefault();
    err |= context->jplDe()->openDefault();
    err |= context->eop()->loadDefault();
    //err |= context->spaceWeather()->loadDefault();
    err |= context->iauXYSPrecomputed()->loadDefault();
    err |= context->solarSystem()->loadDefault();

    context->setEpoch(TimePoint::TodayUTC());

    if(err != eNoError) {
        aError(_("初始化失败，有部分数据文件加载失败"));
    }

    // 确保插件已扫描
    aEnsurePluginsScanned();

    return err;
}


errc_t aInitializeByConfig(DataContext* context, const InitalizeConfig& config)
{
    errc_t err = 0;

    std::string dataDir = config.dataDir_;
    if(dataDir.empty())
        dataDir = aDataDirGetDefault();
    std::error_code rc;
    bool isEmpty = fs::is_empty(dataDir, rc);
    // 如果 dataDir 为空或者目录不存在
    if(isEmpty || rc)
    {
        aInfo(_("数据文件夹 '%s' 为空或不存在"), config.dataDir_.c_str());
        #ifndef AST_DISABLE_AUTO_DOWNLOAD_DATA
        err = aDownloadData(dataDir);
        if(err != eNoError) return err;
        #else
        return eErrorNotFound;
        #endif
    }

    // init global context
    context->setDataDir(dataDir);

    auto globalCxt = aGlobalContext_Get();
    if(!globalCxt->iauXYS()->isLoaded())
    {
        err |= globalCxt->iauXYS()->load(
            config.iauxFile_, config.iauyFile_, config.iausFile_
        );
    }
    
    // init thread local data context
    // spk 星历要在太阳系天体之前加载
    err |= loadSPK(config.spkFiles_);

    if(!config.leapSecondFile_.empty())
    {
        err |= context->leapSecond()->load(config.leapSecondFile_);
        if(context->leapSecond()->data().size() != 28)
            aWarning(_("所指定的闰秒数据文件中, 数据项数量不为标准的28个"));
    }
    err |= context->jplDe()->open(config.jplDeFile_.c_str());
    err |= context->eop()->load(config.eopFile_);
    // err |= context->spaceWeather()->load(config.spaceWeatherFile_);
    err |= context->iauXYSPrecomputed()->load(config.iauXYSPrecomputedFile_);
    err |= context->solarSystem()->load(config.solarSystemDir_);
    context->setEpoch(TimePoint::TodayUTC());

    if(err != eNoError) {
        aWarning(_("初始化失败，有部分数据文件加载失败"));
    }

    // 确保插件已扫描
    aEnsurePluginsScanned();
    
    return err;
}



errc_t aInitializeByConfig(DataContext* context)
{
    InitalizeConfig initalizeConfig;
    _aGetInitalizeConfig_FromContextConfig(context, initalizeConfig);
    return aInitializeByConfig(context, initalizeConfig);
}

errc_t aInitializeByConfig(StringView configfile)
{
    auto context = aDataContext_GetCurrent();
    errc_t rc = context->config()->load(configfile);
    if(rc) return rc;
    return aInitializeByConfig(context);
}

errc_t aInitializeConfig(DataContext* context)
{
    fs::path libdir = aLibDir();
    fs::path startupConfigFile = libdir / AST_PROJECT_NAME "_startup_file.txt";
    if(fs::is_regular_file(startupConfigFile))
    {
        return context->config()->load(startupConfigFile.string());
    }else{
        fs::path exedir = aExeDir();
        startupConfigFile = exedir / AST_PROJECT_NAME "_startup_file.txt";  
        if(fs::is_regular_file(startupConfigFile))
        {
            return context->config()->load(startupConfigFile.string());
        }
    }
    return eErrorNotFound;
}

errc_t aInitialize(DataContext* context)
{
    InitalizeConfig initalizeConfig;
    _aGetInitalizeConfig(context, initalizeConfig);
    return aInitializeByConfig(context, initalizeConfig);
}


errc_t aInitialize()
{
    auto context = aDataContext_GetCurrent();
    return aInitialize(context);
}


errc_t aUninitialize()
{
    if (g_defaultDataContext) {
        if (t_currentDataContext == g_defaultDataContext.get()) {
            t_currentDataContext = nullptr;
        }
        g_defaultDataContext = nullptr;
    }
    // 线程局部变量 t_currentDataContext 通常不需要在此处显式删除，
    // 因为它指向的是 g_defaultGlobalContext，并且会在线程退出时自动销毁。
    return eNoError;
}

std::string aDataDirGet()
{
    std::string datadir;
    errc_t rc = aDataDirGet(datadir);
    A_UNUSED(rc);
    return datadir;
}

errc_t aDataDirGet(std::string &datadir)
{
    auto context = t_currentDataContext;
    if(!context)
    {
        return aDataDirGetDefault(datadir);
    }
    else if (A_UNLIKELY(context->dataDir().empty())) 
    {
        errc_t rc = aDataDirGetDefault(datadir);
        if(rc == eNoError)
            aDataDirSet(datadir);
        return rc;
    }
    datadir = context->dataDir();
    return eNoError;
}

errc_t aDataDirSet(StringView dirpath)
{
    if (!fs::is_directory(std::string(dirpath))) {
        aError(_("输入的路径 '%.*s' 不是目录"), dirpath.size(), dirpath.data());
        return eErrorInvalidParam;
    }
    auto context = aDataContext_GetCurrent();
    context->setDataDir(dirpath);
    if(!context->isInitialized())
    {
        aWarning(_("数据上下文尚未初始化"));
    }
    return eNoError;
}




DataContext* aDataContext_GetDefault()
{
    if (A_UNLIKELY(!g_defaultDataContext)) {
        g_defaultDataContext.reset(aDataContext_New());
    }
    return g_defaultDataContext.get();
}

DataContext* aDataContext_GetCurrent()
{
    if (A_UNLIKELY(!t_currentDataContext)) {
        auto context = aDataContext_GetDefault();
        aDataContext_SetCurrent(context);
    }
    return t_currentDataContext;
}

DataContext* aDataContext_EnsureCurrent()
{
    if (A_UNLIKELY(!t_currentDataContext))
    {
        auto context = aDataContext_GetDefault();
        aDataContext_SetCurrent(context);
        if(!context->isInitialized())
        {
            aInitialize(context);
        }
    }
    return t_currentDataContext;
}


void aDataContext_SetCurrent(DataContext *context)
{
    t_currentDataContext = context;
}

EOP * aDataContext_GetEOP()
{
    auto context = aDataContext_EnsureCurrent();
    return context->eop();
}

SolarSystem *aDataContext_GetSolarSystem()
{
    auto context = aDataContext_EnsureCurrent();
    return context->solarSystem();
}

IAUXYSPrecomputed* aDataContext_GetIAUXYSPrecomputed()
{
    auto context = aDataContext_EnsureCurrent();
    return context->iauXYSPrecomputed();
}

StartupConfig *aDataContext_GetConfig()
{
    auto context = aDataContext_GetCurrent();
    if(context->config()->empty()){
        aInitializeConfig(context);
    }
    return context->config();
}

DataContext *aDataContext_New()
{
    return new DataContext{};
}

// ----------
// Leap Second
// ----------


double aLeapSecondUTC(double jdUTC)
{
    auto context = aDataContext_EnsureCurrent();
    return context->leapSecond()->leapSecondUTC(jdUTC);
}

double aLeapSecondUTCMJD(double mjdUTC)
{
    auto context = aDataContext_EnsureCurrent();
    return context->leapSecond()->leapSecondUTCMJD(mjdUTC);
}

// ----------
// JPL DE
// ----------


errc_t aJplDeGetPosVelICRF(
    const TimePoint& time,
    int target,
    int referenceBody,
    Vector3d& pos,
    Vector3d& vel
)
{
    auto context = aDataContext_EnsureCurrent();
    return context->jplDe()->getPosVelICRF(time, (JplDe::EDataCode)target, (JplDe::EDataCode)referenceBody, pos, vel);
}

errc_t aJplDeGetPosICRF(
    const TimePoint& time,
    int target,
    int referenceBody,
    Vector3d& pos
)
{
    auto context = aDataContext_EnsureCurrent();
    return context->jplDe()->getPosICRF(time, (JplDe::EDataCode)target, (JplDe::EDataCode)referenceBody, pos);
}

errc_t aJplDeGetNutation(const TimePoint &time, double &dpsi, double &deps)
{
    auto context = aDataContext_EnsureCurrent();
    return context->jplDe()->getNutation(time, dpsi, deps);
}

errc_t aJplDeGetLibration(const TimePoint &time, Euler &ang, Euler& angRate)
{
    auto context = aDataContext_EnsureCurrent();
    return context->jplDe()->getLibration(time, ang, angRate);
}

errc_t aJplDeGetLibration(const TimePoint &time, Euler &ang)
{
    auto context = aDataContext_EnsureCurrent();
    return context->jplDe()->getLibration(time, ang);
}


errc_t aJplDeGetInterval(TimeInterval& interval)
{
    auto context = aDataContext_EnsureCurrent();
    return context->jplDe()->getInterval(interval);
}

int aJplDeNum()
{
    auto context = aDataContext_EnsureCurrent();
    return context->jplDe()->getEphemVersion();
}

errc_t aJplDeGetBodyGM(int bodyIndex, double& GM)
{
    auto context = aDataContext_EnsureCurrent();
    return context->jplDe()->getBodyGM((JplDe::EDataCode)bodyIndex, GM);
}


errc_t aJplDeOpen(const char *filepath)
{
    auto context = aDataContext_EnsureCurrent();
    return context->jplDe()->open(filepath);
}

void aJplDeClose()
{
    auto context = aDataContext_EnsureCurrent();
    context->jplDe()->close();
}


// ----------
// EOP
// ----------


double aUT1MinusUTC_UTC(const JulianDate &jdUTC)
{
    auto context = aDataContext_EnsureCurrent();
    return context->eop()->getUT1MinusUTC_UTC(jdUTC);
}

void aPoleMotion(const TimePoint &tp, double &x, double &y)
{
    auto context = aDataContext_EnsureCurrent();
    context->eop()->getPoleMotion(tp, x, y);
}

void aPoleMotionUTC(const JulianDate &jdUTC, double &x, double &y)
{
    auto context = aDataContext_EnsureCurrent();
    context->eop()->getPoleMotionUTC(jdUTC, x, y);
}

double aLOD(const TimePoint &tp)
{
    auto context = aDataContext_EnsureCurrent();
    return context->eop()->getLOD(tp);
}

// ----------
// XYS
// ----------

void aTheoreticalXYS_IERS2010(double t, array3d& xys)
{
    auto globalCxt = aGlobalContext_Get();
    // 根据IERS 2010规范，计算行星基础参数
    FundamentalArguments fundargs{};
    aFundamentalArguments_IERS2010(t, fundargs);
    // 根据IERS 2010规范，计算xys值
    globalCxt->iauXYS()->eval(t, fundargs, xys);
}

struct XYSCache
{
    double t;
    array3d xys;
};

A_THREAD_LOCAL XYSCache tXYSCache{std::numeric_limits<double>::quiet_NaN(), {0.0, 0.0, 0.0}};

void aTheoreticalXYS_IERS2010_Cache(double t, array3d& xys)
{
    if (t == tXYSCache.t) {
        xys = tXYSCache.xys;
    }else{
        aTheoreticalXYS_IERS2010(t, xys);
        tXYSCache.t = t;
        tXYSCache.xys = xys;
    }
}

void aTheoreticalXYS_IERS2010(const TimePoint& tp, array3d& xys)
{
    double t = tp.julianCenturyFromJ2000TT();
    aTheoreticalXYS_IERS2010_Cache(t, xys);
}

void aTheoreticalXYS_IERS2010_TT(const JulianDate& jdTT, array3d& xys)
{
    double t = jdTT.julianCenturyFromJ2000();
    aTheoreticalXYS_IERS2010_Cache(t, xys);
}

errc_t aTheoreticalXYS_IERS2010Precomputed(const TimePoint& tp, array3d& xys)
{
    auto context = aDataContext_EnsureCurrent();
    return context->iauXYSPrecomputed()->getValue(tp, xys);
}


void aTheoreticalXYS(const TimePoint& tp, array3d& xys)
{
    if (aTheoreticalXYS_IERS2010Precomputed(tp, xys) != eNoError) {
        aTheoreticalXYS_IERS2010(tp, xys);
    }
}


void aXYCorrection(const TimePoint &tp, array2d &xyCorrection)
{
    auto context = aDataContext_EnsureCurrent();
    context->eop()->getXYCorrection(tp, xyCorrection);
}

void aXYS_IERS2010(const TimePoint& tp, array3d& xys)
{
    aTheoreticalXYS_IERS2010(tp, xys);
    // 应用EOP中的XY修正量
    // 参考IERS 2010规范 5.9节 P71 的相关说明
    // 应该先计算得到S，然后再应用XY修正量？
    // 这个先后顺序应该影响很小
    array2d xyCorrection;
    aXYCorrection(tp, xyCorrection);
    xys[0] += xyCorrection[0];
    xys[1] += xyCorrection[1];
}


void aXYS(const TimePoint &tp, array3d &xys)
{
    aTheoreticalXYS(tp, xys);
    // 应用EOP中的XY修正量
    // 参考IERS 2010规范 5.9节 P71 的相关说明
    // 应该先计算得到S，然后再应用XY修正量？
    // 这个先后顺序应该影响很小
    array2d xyCorrection;
    aXYCorrection(tp, xyCorrection);
    xys[0] += xyCorrection[0];
    xys[1] += xyCorrection[1];
}


// ----------
// SolarSystem
// ----------


SolarSystem *aGetSolarSystem()
{
    auto context = aDataContext_EnsureCurrent();
    return context->solarSystem();
}

CelestialBody *aGetBody(StringView name)
{
    auto context = aDataContext_EnsureCurrent();
    return context->solarSystem()->getBody(name);
}

CelestialBody *aGetDefaultBody()
{
    return aGetEarth();
}

CelestialBody* aGetMercury()
{
    auto context = aDataContext_EnsureCurrent();
    return context->solarSystem()->getMercury();
}

CelestialBody* aGetVenus()
{
    auto context = aDataContext_EnsureCurrent();
    return context->solarSystem()->getVenus();
}

CelestialBody* aGetEarth()
{
    auto context = aDataContext_EnsureCurrent();
    return context->solarSystem()->getEarth();
}

CelestialBody* aGetMars()
{
    auto context = aDataContext_EnsureCurrent();
    return context->solarSystem()->getMars();
}

CelestialBody* aGetJupiter()
{
    auto context = aDataContext_EnsureCurrent();
    return context->solarSystem()->getJupiter();
}

CelestialBody* aGetSaturn()
{
    auto context = aDataContext_EnsureCurrent();
    return context->solarSystem()->getSaturn();
}


CelestialBody* aGetUranus()
{
    auto context = aDataContext_EnsureCurrent();
    return context->solarSystem()->getUranus();
}   

CelestialBody* aGetNeptune()
{
    auto context = aDataContext_EnsureCurrent();
    return context->solarSystem()->getNeptune();
}

CelestialBody* aGetPluto()
{
    auto context = aDataContext_EnsureCurrent();
    return context->solarSystem()->getPluto();
}

CelestialBody* aGetMoon()
{
    auto context = aDataContext_EnsureCurrent();
    return context->solarSystem()->getMoon();
}

CelestialBody* aGetSun()
{
    auto context = aDataContext_EnsureCurrent();
    return context->solarSystem()->getSun();
}

CelestialBody *aGetSSBarycenter()
{
    auto context = aDataContext_EnsureCurrent();
    return context->solarSystem()->getSolarSystemBarycenter();
}

CelestialBody *aGetEMBarycenter()
{
    auto context = aDataContext_EnsureCurrent();
    return context->solarSystem()->getEarthMoonBarycenter();
}


// ----------
// Spice
// ----------



errc_t aSpiceGetPosICRF(
    const TimePoint& time,
    int target,
    int referenceBody,
    Vector3d& pos
){
    return JplSpk::getPosICRF(time, target, referenceBody, pos);
}

errc_t aSpiceGetPosVelICRF(
    const TimePoint& time,
    int target,
    int referenceBody,
    Vector3d& pos,
    Vector3d& vel
){
    return JplSpk::getPosVelICRF(time, target, referenceBody, pos, vel);
}


bool aSpiceHasBodyEphemeris(int bodyId)
{
    // 通过测试能否成功获取 J2000.0 TDB 时的星历来判断是否加载了指定天体的星历数据
    double state[6]{};
    return SpiceAPI::Instance()->spkssb(bodyId, 0, "J2000", state) == eNoError;
}

AST_NAMESPACE_END