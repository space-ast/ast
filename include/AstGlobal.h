///
/// @file      AstGlobal.h
/// @brief     
/// @details   ~
/// @author    axel
/// @date      15.11.2025
/// @copyright 版权所有 (C) 2025-present, ast项目.
///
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
 
#pragma once



/*
 * 宏命名规范：
 * 
 * 前缀 A_          ：通用宏，也能用于其他工程
 * 前缀 AST_        ：ast项目专用宏、ast模块相关、ast功能相关宏
 * 前缀 _           ：内部宏
 * 
 * 前缀 AST_WITH_   ：是否带有某个第三方库，宏名由包名确定（AST_WITH_ + 包名大写，非字母数字转下划线），
 *                    例如 fmt -> AST_WITH_FMT、matplotplusplus -> AST_WITH_MATPLOTPLUSPLUS、cpp-httplib -> AST_WITH_CPP_HTTPLIB
 * 前缀 AST_ENABLE_ ：是否启用某个特定特性，通常是性能、调试、功能的开关，例如调试信息、缓存、日志、后缀名称等
 * 前缀 AST_DISABLE_：是否禁用某个特定特性，通常是性能、调试、功能的开关，例如调试信息、缓存、日志、后缀名称等
 * 前缀 AST_USE_    ：是否使用某个实现方法，通常是可选、可替换的实现方式，例如不同的算法、不同的数据结构
 * 前缀 AST_HAS_    ：是否具有某个特定功能，通常是指示标准库是否有某功能，例如是否有某个函数、是否有某个类型
 * */

// 是否启用项目级全局强制包含头文件（由 _AST_FORCE_INCLUDE 指定）
#ifdef _AST_FORCE_INCLUDE
#   include _AST_FORCE_INCLUDE
#endif

#include "AstCompiler.h"    // 通用宏
#include "AstConfig.h"      // 编译期配置宏

#include <stddef.h>         // for size_t
#include <stdint.h>         // for uint32_t
#ifdef __cplusplus
#include <array>            // for array
// #include <string_view>
#endif

/// 项目专用宏
#if defined AST_ENABLE_NAMESPACE && defined(__cplusplus) 
#   define _AST ::ast:: 
#	define AST_NAMESPACE ast
#	define AST_NAMESPACE_BEGIN namespace AST_NAMESPACE{
#	define AST_NAMESPACE_END   }
#	define AST_USING_NAMESPACE using namespace AST_NAMESPACE;
#	define AST_PREPEND_NAMESPACE(name) ::AST_NAMESPACE::name
#	define AST_DECL_TYPE_ALIAS(name) typedef AST_PREPEND_NAMESPACE(name) A##name;
#else
#   ifdef __cplusplus
#       define _AST ::
#   else
#       define _AST 
#   endif
#	define AST_NAMESPACE 
#	define AST_NAMESPACE_BEGIN 
#	define AST_NAMESPACE_END   
#	define AST_USING_NAMESPACE 
#	define AST_PREPEND_NAMESPACE(name) ::name
#	define AST_DECL_TYPE_ALIAS(name)
#endif

// 共享库导入/导出声明，对应 AstConfig.h 中的 AST_DISABLE_SHARED_LIBRARY_* 配置宏：
// AST_DISABLE_SHARED_LIBRARY_IMPORT 清空“导入”声明（静态链接、源码内嵌时使用），
// AST_DISABLE_SHARED_LIBRARY_EXPORT 清空“导出”声明（构建静态库时使用），
// 两者同时定义时下面所有模块的 AST_*_API 均展开为空宏。
#if defined(AST_DISABLE_SHARED_LIBRARY_IMPORT)
#   define AST_DECL_IMPORT
#else
#   define AST_DECL_IMPORT A_DECL_IMPORT
#endif

#if defined(AST_DISABLE_SHARED_LIBRARY_EXPORT)
#   define AST_DECL_EXPORT
#else
#   define AST_DECL_EXPORT A_DECL_EXPORT
#endif

#if defined(A_CLANG)
#   define AST_DISABLE_ASSIGN_TO_TEMPORARY(Class)
#else
#   define AST_DISABLE_ASSIGN_TO_TEMPORARY(Class) A_DISABLE_ASSIGN_TO_TEMPORARY(Class)
#endif

// 定义调试库后缀
#if defined(_WIN32)
#   define _AST_DEBUG_SUFFIX "_d"
#   define _AST_ENABLE_DEBUG_SUFFIX  // 内部宏，标识库的调试版本是否有后缀
#   define AST_APPEND_DEBUG(NAME) NAME _AST_DEBUG_SUFFIX
#else
#   define _AST_DEBUG_SUFFIX ""
#   undef  _AST_ENABLE_DEBUG_SUFFIX
#   define AST_APPEND_DEBUG(NAME) NAME
#endif

// 库链接名称前缀
#ifndef _AST_LIB_PREFIX
#   define _AST_LIB_PREFIX ""
#else
#   define _AST_ENABLE_LIB_PREFIX
#endif

// 库链接名称后缀
#if !defined(_AST_LIB_SUFFIX)
#   ifdef _DEBUG
#       define _AST_ENABLE_LIB_SUFFIX
#       define _AST_LIB_SUFFIX _AST_DEBUG_SUFFIX
#   else
#       define _AST_LIB_SUFFIX ""
#   endif
#else
#   define _AST_ENABLE_LIB_SUFFIX
#endif

// 库链接名称
#ifdef _AST_ENABLE_LIB_SUFFIX
    #define AST_LIB_LINKNAME(NAME) _AST_LIB_PREFIX  NAME  _AST_LIB_SUFFIX
#else
    #define AST_LIB_LINKNAME(NAME) _AST_LIB_PREFIX  NAME
#endif

// 定义访问函数
#define AST_DEF_ACCESS_METHOD(TYPE, NAME) TYPE NAME() const{return NAME##_;} TYPE& NAME(){return NAME##_;}

#ifdef AST_PROPERTIES_MARK
#   define AST_PROPERTIES AST_PROPERTIES_MARK public
#else
#   define AST_PROPERTIES public
#endif
#define PROPERTIES AST_PROPERTIES


// 字符串宏，用于在编译时将字符串转换为内部运行时编码
// 当前内部运行时采用utf-8编码，所有字符串字面量都需要在编译时转换为utf-8编码
// 但是考虑到为了有可能会采用其他编码，例如utf-16等，所以这里保留宏定义
#define _aText(x) (u8 ## x)
#ifdef A_CXX20
#   define aText(x) (reinterpret_cast<const char*>(u8 ## x))
#else
#   define aText(x) (u8 ## x)
#endif

// 用于标记翻译字符串，不进行即时翻译
#ifndef N_
    #define N_(String) String
#endif

// 用于标记带上下文的翻译字符串，不进行即时翻译
#ifndef NC_
    #define NC_(Context, String) String
#endif


#if defined(_MSC_VER) && !defined(__clang__)  // clang 的默认执行字符集本就是 utf-8，无需设置
#   pragma warning(disable: 4251)   // 禁用未导出的符号警告，因为一些类使用了stl等模板容器
#   if defined(AST_BUILD) && _MSC_FULL_VER <= 190023918
    // VS2015 Update 2 之前的版本 (190023918) 不支持 /utf-8 选项
    // 故采用 A_EXECUTION_CHARSET_UTF8 指定运行时编码
    // 仅在编译时启用，避免污染其他项目的字符串运行时编码
    // 该宏展开为 __pragma(execution_character_set("utf-8")) 
    A_EXECUTION_CHARSET_UTF8  
#   endif
#endif

// 脚本模块导出声明
#ifdef AST_BUILD_LIB_SCRIPT
#    define AST_SCRIPT_API AST_DECL_EXPORT
#else
#    define AST_SCRIPT_API AST_DECL_IMPORT
#endif
#define AST_SCRIPT_CAPI A_DECL_EXTERN_C AST_SCRIPT_API


// 核心模块导出声明
#ifdef AST_BUILD_LIB_CORE
#    define AST_CORE_API AST_DECL_EXPORT
#else
#    define AST_CORE_API AST_DECL_IMPORT
#endif
#define AST_CORE_CAPI A_DECL_EXTERN_C AST_CORE_API

// 优化模块导出声明
#ifdef AST_BUILD_LIB_OPT
#    define AST_OPT_API AST_DECL_EXPORT
#else
#    define AST_OPT_API AST_DECL_IMPORT
#endif
#define AST_OPT_CAPI  A_DECL_EXTERN_C AST_OPT_API

// 数学模块导出声明
#ifdef AST_BUILD_LIB_MATH
#    define AST_MATH_API AST_DECL_EXPORT
#else
#    define AST_MATH_API AST_DECL_IMPORT
#endif
#define AST_MATH_CAPI A_DECL_EXTERN_C AST_MATH_API

// 工具模块导出声明
#ifdef AST_BUILD_LIB_UTIL
#    define AST_UTIL_API AST_DECL_EXPORT
#else
#    define AST_UTIL_API AST_DECL_IMPORT
#endif
#define AST_UTIL_CAPI A_DECL_EXTERN_C AST_UTIL_API

// 天文计算器模块导出声明
#if defined AST_BUILD_LIB_CALC
#    define AST_CALC_API AST_DECL_EXPORT
#else
#    define AST_CALC_API AST_DECL_IMPORT
#endif
#define AST_CALC_CAPI A_DECL_EXTERN_C AST_CALC_API

// 仿真模块导出声明
#if defined AST_BUILD_LIB_SIM
#    define AST_SIM_API AST_DECL_EXPORT
#else
#    define AST_SIM_API AST_DECL_IMPORT
#endif
#define AST_SIM_CAPI A_DECL_EXTERN_C AST_SIM_API

// 引擎模块导出声明
#ifdef AST_BUILD_LIB_ENGINE
#    define AST_ENGINE_API AST_DECL_EXPORT
#else
#    define AST_ENGINE_API AST_DECL_IMPORT
#endif
#define AST_ENGINE_CAPI A_DECL_EXTERN_C AST_ENGINE_API

// 模拟模块导出声明
#ifdef AST_BUILD_LIB_MOCK
#    define AST_MOCK_API AST_DECL_EXPORT
#else
#    define AST_MOCK_API AST_DECL_IMPORT
#endif
#define AST_MOCK_CAPI A_DECL_EXTERN_C AST_MOCK_API

// 绘图模块导出声明
#ifdef AST_BUILD_LIB_PLOT
#    define AST_PLOT_API AST_DECL_EXPORT
#else
#    define AST_PLOT_API AST_DECL_IMPORT
#endif
#define AST_PLOT_CAPI A_DECL_EXTERN_C AST_PLOT_API

// UiCore模块导出声明
#ifdef AST_BUILD_LIB_UICORE
#    define AST_UICORE_API AST_DECL_EXPORT
#else
#    define AST_UICORE_API AST_DECL_IMPORT
#endif
#define AST_UICORE_CAPI A_DECL_EXTERN_C AST_UICORE_API

// Chart模块导出声明
#ifdef AST_BUILD_LIB_CHART
#    define AST_CHART_API AST_DECL_EXPORT
#else
#    define AST_CHART_API AST_DECL_IMPORT
#endif
#define AST_CHART_CAPI A_DECL_EXTERN_C AST_CHART_API

// 可视化模块导出声明
#ifdef AST_BUILD_LIB_GFX
#    define AST_GFX_API AST_DECL_EXPORT
#else
#    define AST_GFX_API AST_DECL_IMPORT
#endif
#define AST_GFX_CAPI A_DECL_EXTERN_C AST_GFX_API

// 天气模型模块导出声明
#ifdef AST_BUILD_LIB_WEATHER
#    define AST_WEATHER_API AST_DECL_EXPORT
#else
#    define AST_WEATHER_API AST_DECL_IMPORT
#endif
#define AST_WEATHER_CAPI A_DECL_EXTERN_C AST_WEATHER_API


/// SPICE模块导出声明
#ifdef AST_BUILD_LIB_SPICE
#    define AST_SPICE_API AST_DECL_EXPORT
#else
#    define AST_SPICE_API AST_DECL_IMPORT
#endif
#define AST_SPICE_CAPI A_DECL_EXTERN_C AST_SPICE_API


/// 测试模块导出声明
#ifdef AST_BUILD_LIB_TEST
#    define AST_TEST_API AST_DECL_EXPORT
#else
#    define AST_TEST_API AST_DECL_IMPORT
#endif
#define AST_TEST_CAPI A_DECL_EXTERN_C AST_TEST_API

// 序列化模块导出声明
// #ifdef AST_BUILD_LIB_SERDE
// #    define AST_SERDE_API AST_DECL_EXPORT
// #else
// #    define AST_SERDE_API AST_DECL_IMPORT
// #endif
// #define AST_SERDE_CAPI A_DECL_EXTERN_C AST_SERDE_API


// 加载模块导出声明
#ifdef AST_BUILD_LIB_LOADER
#    define AST_LOADER_API AST_DECL_EXPORT
#else
#    define AST_LOADER_API AST_DECL_IMPORT
#endif
#define AST_LOADER_CAPI A_DECL_EXTERN_C AST_LOADER_API


// 报表模块导出声明
#ifdef AST_BUILD_LIB_REPORT
#    define AST_REPORT_API AST_DECL_EXPORT
#else
#    define AST_REPORT_API AST_DECL_IMPORT
#endif
#define AST_REPORT_CAPI A_DECL_EXTERN_C AST_REPORT_API


// Harness模块导出声明
#ifdef AST_BUILD_LIB_HARNESS
#    define AST_HARNESS_API AST_DECL_EXPORT
#else
#    define AST_HARNESS_API AST_DECL_IMPORT
#endif
#define AST_HARNESS_CAPI A_DECL_EXTERN_C AST_HARNESS_API

// Agent模块导出声明
#ifdef AST_BUILD_LIB_AGENT
#    define AST_AGENT_API AST_DECL_EXPORT
#else
#    define AST_AGENT_API AST_DECL_IMPORT
#endif
#define AST_AGENT_CAPI A_DECL_EXTERN_C AST_AGENT_API

// UiPilot模块导出声明
#ifdef AST_BUILD_LIB_UIPILOT
#    define AST_UIPILOT_API AST_DECL_EXPORT
#else
#    define AST_UIPILOT_API AST_DECL_IMPORT
#endif
#define AST_UIPILOT_CAPI A_DECL_EXTERN_C AST_UIPILOT_API

// COM封装模块导出声明
#ifdef AST_BUILD_LIB_COM
#   define AST_COM_API AST_DECL_EXPORT
#else
#   define AST_COM_API AST_DECL_IMPORT
#endif
#define AST_COM_CAPI A_DECL_EXTERN_C AST_COM_API


// 命令模块导出声明
#ifdef AST_BUILD_LIB_CMD
#   define AST_CMD_API AST_DECL_EXPORT
#else
#   define AST_CMD_API AST_DECL_IMPORT
#endif
#define AST_CMD_CAPI A_DECL_EXTERN_C AST_CMD_API


// 分析模块导出声明
#ifdef AST_BUILD_LIB_ANALYZER
#    define AST_ANALYZER_API AST_DECL_EXPORT
#else
#    define AST_ANALYZER_API AST_DECL_IMPORT
#endif
#define AST_ANALYZER_CAPI A_DECL_EXTERN_C AST_ANALYZER_API


// 故障捕获模块导出声明
#ifdef AST_BUILD_LIB_FAULT
#    define AST_FAULT_API AST_DECL_EXPORT
#else
#    define AST_FAULT_API AST_DECL_IMPORT
#endif
#define AST_FAULT_CAPI A_DECL_EXTERN_C AST_FAULT_API

#ifndef AST_PROJECT_NAME
#   define AST_PROJECT_NAME "ast"
#endif

// UiAI模块导出声明
#ifdef AST_BUILD_LIB_UIAI
#    define AST_UIAI_API AST_DECL_EXPORT
#else
#    define AST_UIAI_API AST_DECL_IMPORT
#endif
#define AST_UIAI_CAPI A_DECL_EXTERN_C AST_UIAI_API


// UiUtil模块导出声明
#ifdef AST_BUILD_LIB_UIUTIL
#    define AST_UIUTIL_API AST_DECL_EXPORT
#else
#    define AST_UIUTIL_API AST_DECL_IMPORT
#endif
#define AST_UIUTIL_CAPI A_DECL_EXTERN_C AST_UIUTIL_API


// 可视化模块导出声明
#ifdef AST_BUILD_LIB_VISUALIZATION
#    define AST_VISUALIZATION_API AST_DECL_EXPORT
#else
#    define AST_VISUALIZATION_API AST_DECL_IMPORT
#endif
#define AST_VISUALIZATION_CAPI A_DECL_EXTERN_C AST_VISUALIZATION_API


#if defined(AST_USE_EIGEN_MATRIX) && defined(__cplusplus)
#undef min
#undef max
#include <Eigen/Core>
#include <Eigen/Dense>
#endif

AST_NAMESPACE_BEGIN

/// 项目公共枚举


/// @brief 错误码
typedef enum EError
{
    eError = -1,            ///< 通用错误
	eNoError = 0,           ///< 没有错误
    eErrorNullPtr = 1,      ///< 空指针错误
    eErrorNullInput,        ///< 输入参数是空指针
    eErrorInvalidParam,     ///< 非法输入参数
    eErrorNotInit,          ///< 没有初始化
    eErrorInvalidFile,      ///< 文件格式错误
    eErrorInvalidType,      ///< 类型错误
    eErrorInvalidValue,     ///< 值错误
    eErrorParse,            ///< 解析错误
    eErrorReadonly,         ///< 只读属性
    eErrorMaxIter,          ///< 最大迭代次数
    eErrorDivideByZero,     ///< 除零错误
    eErrorOutOfRange,       ///< 超出范围
    eErrorNotFound,         ///< 未找到
    eErrorNotImplemented,   ///< 未实现
    eErrorUnsupported,      ///< 不支持的类型
    eErrorCancelled,        ///< 操作被中止/取消
    eErrorBusy,             ///< 被占用
} AEError;



/// 项目类型前置声明

/*
 * @note
 * 下面这些别名用于类型元信息标注，例如：
 * ```
 * class Demo{
 * PROPERTIES:
 *   time_d   timestamp;        // 时间量纲
 *   angle_d  heading;          // 角度量纲
 *   length_d distance;         // 长度量纲
 * };
 * ```
 * 通过这些标注，反射工具(例如libclang)可以识别这些类型，提取其属性元信息，然后生成相应代码，例如动态反射、序列化
 * 使用 `_d` 后缀，表示 dimension 和 double，避免了使用 `_t` 后缀与标准库 `time_t` 的冲突
 */ 
typedef double length_d, mass_d, time_d, area_d, speed_d, force_d, energy_d,
    power_d, angle_d, angvel_d, temperature_d, density_d, pressure_d, magfield_d;


typedef int errc_t;           ///< 错误码类型(error code type)
typedef double ImpreciseJD;  ///< 儒略日(注意单个double的数值精度不够)
typedef double ImpreciseMJD; ///< 简约儒略日(注意单个double的数值精度不够)
typedef uint32_t color_t;    ///< 颜色值
typedef uint32_t ObjectId;   ///< 对象ID
typedef double real_t;       ///< 实数类型
typedef void* ptr_t;         ///< 指针类型

#ifdef __cplusplus

enum EColor: color_t;
typedef std::array<double, 6> array6d;
typedef std::array<double, 4> array4d;
typedef std::array<double, 3> array3d;
typedef std::array<double, 2> array2d;


template<typename _Scalar, size_t N>
class VectorN;

template<typename _Scalar, size_t M, size_t N>
class MatrixMN;

#define _AST_STORAGE_ORDER_COL_MAJOR 0       ///< 列优先存储
#define _AST_STORAGE_ORDER_ROW_MAJOR 1       ///< 行优先存储

#define _AST_MATRIX_IS_COL_MAJOR (_AST_MATRIX_STORAGE_ORDER == _AST_STORAGE_ORDER_COL_MAJOR)    ///< 矩阵是否为列优先存储
#define _AST_MATRIX_IS_ROW_MAJOR (_AST_MATRIX_STORAGE_ORDER == _AST_STORAGE_ORDER_ROW_MAJOR)    ///< 矩阵是否为行优先存储

#if defined(AST_USE_EIGEN_MATRIX)  // 使用 Eigen 库中的矩阵向量定义

// 判断 Eigen 库矩阵的默认存储顺序：行优先存储或列优先存储
#   if defined(EIGEN_DEFAULT_TO_ROW_MAJOR)
#       define _AST_MATRIX_STORAGE_ORDER _AST_STORAGE_ORDER_ROW_MAJOR
#       define _AST_EIGEN_DEFAULT_MATRIX_STORAGE_ORDER_OPTION Eigen::RowMajor
#   else
#       define _AST_MATRIX_STORAGE_ORDER _AST_STORAGE_ORDER_COL_MAJOR
#       define _AST_EIGEN_DEFAULT_MATRIX_STORAGE_ORDER_OPTION Eigen::ColMajor
#   endif

using Vector3d = ::Eigen::Matrix<double, 3, 1, _AST_EIGEN_DEFAULT_MATRIX_STORAGE_ORDER_OPTION>;
using Vector6d = ::Eigen::Matrix<double, 6, 1, _AST_EIGEN_DEFAULT_MATRIX_STORAGE_ORDER_OPTION>;

using Matrix3d = ::Eigen::Matrix<double, 3, 3, _AST_EIGEN_DEFAULT_MATRIX_STORAGE_ORDER_OPTION>;
using Matrix8d = ::Eigen::Matrix<double, 8, 8, _AST_EIGEN_DEFAULT_MATRIX_STORAGE_ORDER_OPTION>;
using Matrix6d = ::Eigen::Matrix<double, 6, 6, _AST_EIGEN_DEFAULT_MATRIX_STORAGE_ORDER_OPTION>;

#else   // 否则，使用项目内置的矩阵向量定义

// 项目内置的矩阵使用的是行优先存储
#define _AST_MATRIX_STORAGE_ORDER _AST_STORAGE_ORDER_ROW_MAJOR

typedef VectorN<double, 3> Vector3d;
typedef VectorN<double, 6> Vector6d;

typedef MatrixMN<double, 3, 3> Matrix3d;
typedef MatrixMN<double, 8, 8> Matrix8d;
typedef MatrixMN<double, 6, 6> Matrix6d;

#endif


template<typename _Char>
class StringViewBasic;

typedef StringViewBasic<char>    StringView;
typedef StringViewBasic<wchar_t> WStringView;
// typedef std::string_view     StringView;
// typedef std::wstring_view    WStringView;

class Color;                 ///< 颜色

class Quaternion;            ///< 四元数
class Euler;                 ///< 欧拉角
class AngleAxis;             ///< 轴角

class CartState;             ///< 直角坐标
class KeplerianElements;     ///< 开普勒轨道根数(存储真近点角)
class KeplerianElementsM;    ///< 开普勒轨道根数(存储平近点角)
class ModKeplerianElements;  ///< 改进开普勒轨道根数
class EquinoctialElements;   ///< 春分点根数
class ModEquinoctialElements;///< 改进春分点根数
class DelaunayElements;      ///< 德洛奈根数
class BPlaneElements;        ///< B平面根数
class SphericalElements;     ///< 球坐标轨道根数
class MixedSphericalElements;///< 混合球坐标轨道根数
class GeodeticElements;      ///< 大地坐标轨道根数

using OrbElem = KeplerianElements;
using ModOrbElem = ModKeplerianElements;
using EquinElem = EquinoctialElements;
using ModEquinElem = ModEquinoctialElements;
using DelaunayElem = DelaunayElements;
using BPlaneElem = BPlaneElements;
using SphericalElem = SphericalElements;
using MixedSphericalElem = MixedSphericalElements;
using GeodeticElem = GeodeticElements;

class TLELines;              ///< TLE 行
class TLE;                   ///< TLE 根数
class SGP4;                  ///< SGP4 轨道模型

class GeodeticPoint;         ///< 大地坐标
class LatLon;                ///< 纬度经度坐标
class LatLonAlt;             ///< 纬经高坐标
class TrackingCoordinates;   ///< 测量/跟踪坐标(AER)
using AER = TrackingCoordinates;

class State;                 ///< 状态
class StateCartesian;        ///< 直角坐标状态
class StateKeplerian;        ///< 经典轨道状态
class SpacecraftState;       ///< 航天器状态

class SpacecraftParam;       ///< 航天器参数

class Object;                ///< 对象
class Class;                 ///< 类
class Property;              ///< 属性
using Type = Class;          ///< 类型

class TimePoint;            ///< 时间点
class TimeList;             ///< 时间点列表
class TimeInterval;         ///< 时间段
class TimeIntervalList;     ///< 绝对时间段列表
class TimePointRange;       ///< 时间点采样范围
class Interval;             ///< 相对时间段
class IntervalList;         ///< 相对时间段列表
class JulianDate;           ///< 儒略日
class ModJulianDate;        ///< 简约儒略日

class MatrixRotation;        ///< 旋转(矩阵实现)
class QuaternionRotation;    ///< 旋转(四元数实现)
class Transform;             ///< 变换
class KinematicRotation;     ///< 动力学旋转
class KinematicTransform;    ///< 动力学变换
class AccelerationRotation;  ///< 加速度旋转
class AccelerationTransform; ///< 加速度变换

#ifdef AST_USE_QUATERNION_ROTATION
using Rotation = QuaternionRotation;
#else
using Rotation = MatrixRotation;
#endif

class Frame;                 ///< 坐标系
class Axes;                  ///< 坐标轴
class Point;                 ///< 坐标点
class Vector;                ///< 向量
class Angle;                 ///< 角度
class CelestialBody;         ///< 天体
class BodyShape;             ///< 天体形状
using Body = CelestialBody;  


class Scenario;              ///< 场景对象
class Satellite;             ///< 卫星对象
class Facility;              ///< 设施对象
class Sensor;                ///< 传感器对象
class Access;                ///< 访问对象

class EventTime;             ///< 事件时间
class EventInterval;         ///< 事件时间段

class EventDetector;         ///< 事件检测器

class Identifier;           ///< 标识符
class Value;                ///< 值
class Expr;                 ///< 表达式
class Variable;             ///< 变量
class Interpreter;          ///< 解释器

class BKVParser;            ///< BKV解析器
class JsonValue;            ///< JSON值

class Dimension;            ///< 量纲
class Unit;                 ///< 单位
class Quantity;             ///< 数量值

class VariantVector;        ///< 变类型向量

#endif


inline void nothing(){}

AST_NAMESPACE_END


AST_DECL_TYPE_ALIAS(Vector3d)