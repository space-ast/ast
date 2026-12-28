///
/// @file      MeanElement.hpp
/// @brief     平根数相关函数
/// @details
/// @author    axel
/// @date      2026-12-24
/// @copyright 版权所有 (C) 2026-present, SpaceAST项目.
///
/// SpaceAST项目（https://github.com/space-ast/ast）
/// 本软件基于 Apache 2.0 开源许可证分发。
/// 您可在遵守许可证条款的前提下使用、修改和分发本软件。
/// 许可证全文请见：
///
///    http://www.apache.org/licenses/LICENSE-2.0
///
/// 重要须知：
/// 软件按"现有状态"提供，无任何明示或暗示的担保条件。
/// 除非法律要求或书面同意，作者与贡献者不承担任何责任。
/// 使用本软件所产生的风险，需由您自行承担。

#pragma once

#include "AstGlobal.h"
#include "AstCore/OrbitElement.hpp"

AST_NAMESPACE_BEGIN

/*!
    @addtogroup 
    @{
*/


/// @brief 平根数
class MeanElements: public KeplerianElementsM
{
public:
    template<typename... Args>
    MeanElements(Args... args)
        : KeplerianElementsM{std::forward<Args>(args)...}
    {}
};


/// @brief 将 Brouwer 长周期平根数转换为密切根数
/// @details 基于 Brouwer-Lyddane 解析理论，
///          在长周期平均的平根数基础上恢复长周期项和短周期项，得到密切开普勒根数。
/// @param bml Brouwer 长周期平根数
/// @param j2  J2 带谐系数
/// @param j3  J3 带谐系数
/// @param j4  J4 带谐系数
/// @param j5  J5 带谐系数
/// @param re  中心天体赤道半径（重力场参考半径）
/// @param osc 密切开普勒根数
/// @return 错误码
AST_CORE_CAPI errc_t aBrouwerMeanLongToOsculating(
    const MeanElements& bml, 
    double j2, double j3, double j4, double j5,
    double re,
    KeplerianElementsM& osc
);

/// @brief 将 Brouwer 短周期平根数转换为密切根数
/// @details 基于 Brouwer-Lyddane 解析理论，
///          在短周期平均的平根数基础上只恢复 J2 一阶短周期项，得到密切开普勒根数。
/// @param bms Brouwer 短周期平根数
/// @param j2  J2 带谐系数
/// @param re  中心天体赤道半径（重力场参考半径）
/// @param osc 密切开普勒根数
/// @return 错误码
AST_CORE_CAPI errc_t aBrouwerMeanShortToOsculating(
    const MeanElements& bms, 
    double j2,
    double re,
    KeplerianElementsM& osc
);

/// @brief 将 Kozai-Izsák 平根数转换为密切根数
/// @details 基于 Kozai (1959) 的一阶 J2 短周期解，
/// 采用 Izsák (1963), pp.559-560 的 Hill 正则变量 (rdot, G, H; r, u, h) 的等价参数化 (r, rdot, p, u, i, Omega)
/// 计算短周期项并恢复密切根数，其中 G = sqrt(mu*p)、H = G*cos(i)、h = Omega
/// @param mean Kozai-Izsák 平根数
/// @param gm  中心天体重力常数
/// @param j2  J2 带谐系数
/// @param re  中心天体赤道半径（重力场参考半径）
/// @param osc  密切开普勒根数
/// @return 错误码
/// @par 参考文献
/// - Y. Kozai, "The Motion of a Close Earth Satellite", The Astronomical Journal 64, 367-377 (1959). DOI: 10.1086/107957.
/// - I. G. Izsák, "A Note on Perturbation Theory", The Astronomical Journal 68(8), 559-561 (1963). DOI: 10.1086/109180.
/// - M. Lara, "Efficient Formulation of the Periodic Corrections in Brouwer's Gravity Solution", Mathematical Problems in Engineering 2015, 980652 (2015), Eq. (22). DOI: 10.1155/2015/980652.
AST_CORE_CAPI errc_t aKozaiIzsakMeanToOsculating(
    const MeanElements& mean, 
    double gm,
    double j2,
    double re,
    KeplerianElementsM& osc
);


/// @brief 将密切根数转换为 Brouwer 长周期平根数
/// @details 在正则春分点根数空间中对正变换进行数值反解
/// @param osc 密切开普勒根数
/// @param j2  J2 带谐系数
/// @param j3  J3 带谐系数
/// @param j4  J4 带谐系数
/// @param j5  J5 带谐系数
/// @param re  中心天体赤道半径（重力场参考半径）
/// @param bml Brouwer 长周期平根数
/// @return 错误码
AST_CORE_CAPI errc_t aOsculatingToBrouwerMeanLong(
    const MeanElements& osc, 
    double j2, double j3, double j4, double j5,
    double re,
    KeplerianElementsM& bml
);


/// @brief 将密切根数转换为 Brouwer 短周期平根数
/// @details 在正则春分点根数空间中对正变换进行数值反解
/// @param osc 密切开普勒根数
/// @param j2  J2 带谐系数
/// @param re  中心天体赤道半径（重力场参考半径）
/// @param bms Brouwer 短周期平根数
/// @return 错误码
AST_CORE_CAPI errc_t aOsculatingToBrouwerMeanShort(
    const MeanElements& osc, 
    double j2,
    double re,
    KeplerianElementsM& bms
);


/// @brief 将密切根数转换为 Kozai-Izsák 平根数
/// @details 在等价参数化 (r, rdot, p, u, i, Omega) 空间中对正变换进行数值反解
/// 该参数化对应 Izsák (1963), pp.559-560 的 Hill 正则变量 (rdot, G, H; r, u, h)。
/// @param osc 密切开普勒根数
/// @param gm  中心天体重力常数
/// @param j2  J2 带谐系数
/// @param re  中心天体赤道半径（重力场参考半径）
/// @param mean Kozai-Izsák 平根数
/// @return 错误码
AST_CORE_CAPI errc_t aOsculatingToKozaiIzsakMean(
    const MeanElements& osc, 
    double gm,
    double j2,
    double re,
    KeplerianElementsM& mean
);


/// @brief 将 Brouwer 长周期平根数转换为密切根数
/// @param bml Brouwer 长周期平根数
/// @param earth 地球
/// @param osc  密切开普勒根数
/// @return 错误码
AST_CORE_API errc_t aBrouwerMeanLongToOsculating(
    const MeanElements& bml, 
    const CelestialBody& earth,
    KeplerianElementsM& osc
);

/// @brief 将 Brouwer 短周期平根数转换为密切根数
/// @param bms Brouwer 短周期平根数
/// @param earth 地球
/// @param osc  密切开普勒根数
/// @return 错误码
AST_CORE_API errc_t aBrouwerMeanShortToOsculating(
    const MeanElements& bms, 
    const CelestialBody& earth,
    KeplerianElementsM& osc
);


/// @brief 将 Kozai-Izsák 平根数转换为密切根数
/// @param mean Kozai-Izsák 平根数
/// @param earth 地球
/// @param osc  密切开普勒根数
/// @return 错误码
AST_CORE_API errc_t aKozaiIzsakMeanToOsculating(
    const MeanElements& mean, 
    const CelestialBody& earth,
    KeplerianElementsM& osc
);



/// @brief 将密切根数转换为 Brouwer 长周期平根数
/// @param osc 密切开普勒根数
/// @param earth 地球
/// @param bml Brouwer 长周期平根数
/// @return 错误码
AST_CORE_API errc_t aOsculatingToBrouwerMeanLong(
    const MeanElements& osc, 
    const CelestialBody& earth,
    KeplerianElementsM& bml
);


/// @brief 将密切根数转换为 Brouwer 短周期平根数
/// @param osc 密切开普勒根数
/// @param earth 地球
/// @param bms Brouwer 短周期平根数
/// @return 错误码
AST_CORE_API errc_t aOsculatingToBrouwerMeanShort(
    const MeanElements& osc, 
    const CelestialBody& earth,
    KeplerianElementsM& bms
);


/// @brief 将密切根数转换为 Kozai-Izsák 平根数
/// @param osc 密切开普勒根数
/// @param earth 地球
/// @param mean Kozai-Izsák 平根数
/// @return 错误码
AST_CORE_API errc_t aOsculatingToKozaiIzsakMean(
    const MeanElements& osc, 
    const CelestialBody& earth,
    KeplerianElementsM& mean
);



/*! @} */

AST_NAMESPACE_END
