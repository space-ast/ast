///
/// @file      MeanElement.cpp
/// @brief     平根数相关函数实现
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

#include "MeanElement.hpp"
#include "AstCore/CelestialBody.hpp"
#include "AstUtil/Literals.hpp"
#include "AstUtil/Constants.hpp"
#include "AstUtil/Math.hpp"
#include "AstMath/MathOperator.hpp"
#include <algorithm>
#include <cmath>

AST_NAMESPACE_BEGIN


namespace {

constexpr double kInverseTolerance = 1e-13;
constexpr int kInverseMaxIterations = 25;



double equinoctialStepNorm(const EquinoctialElements& step, const EquinoctialElements& current)
{
	double norm = std::abs(step.a_) / std::max(1.0, std::abs(current.a_));
	norm = std::max(norm, std::abs(step.h_));
	norm = std::max(norm, std::abs(step.k_));
	const double inclinationScale = 1.0 + std::hypot(current.p_, current.q_);
	norm = std::max(norm, std::abs(step.p_) / inclinationScale);
	norm = std::max(norm, std::abs(step.q_) / inclinationScale);
	norm = std::max(norm, std::abs(aNormalizeAngleNegPiToPi(step.lambda_)));
	return norm;
}

template<typename Forward>
errc_t osculatingToBrouwerMeanImpl(
	const KeplerianElementsM& osc,
	const Forward& forward,
	KeplerianElementsM& mean
)
{
	KeplerianElementsM target = osc;
	const double pseudoInclination = 175.0 * kPI / 180.0;
	const bool pseudoState = target[2] > pseudoInclination;
	if (pseudoState)
	{
		target[2] = kPI - target[2];
		target[3] = -target[3];
	}

	EquinoctialElements targetEq;
	coem2ee(target.data(), targetEq.data());

	EquinoctialElements currentEq = targetEq;
	bool converged = false;
	for (int iteration = 0; iteration < kInverseMaxIterations; ++iteration)
	{
		MeanElements forwardMean;
		ee2coem(currentEq.data(), forwardMean.data());
		if (!(forwardMean[0] > 0.0) || forwardMean[1] > 0.99 || forwardMean[2] > kPI)
			break;

		KeplerianElementsM forwardOsc;
		errc_t error = forward(forwardMean, forwardOsc);
		if (error != eNoError)
			return error;

		EquinoctialElements forwardEq;
		coem2ee(forwardOsc.data(), forwardEq.data());

		EquinoctialElements step = targetEq - forwardEq;
		step.lambda_ = aNormalizeAngleNegPiToPi(step.lambda_);

		currentEq = currentEq + step;

		if (equinoctialStepNorm(step, forwardEq) < kInverseTolerance)
		{
			converged = true;
			break;
		}
	}

	if (!converged)
	{
		aError(_("由密切根数反算平根数未收敛"));
		return eErrorMaxIter;
	}

	KeplerianElementsM result;
	ee2coem(currentEq.data(), result.data());
	if (!(result[0] > 0.0) || result[1] > 0.99 || result[2] < 0.0 || result[2] > kPI)
	{
		aError(_("由密切根数反算平根数未收敛"));
		return eErrorMaxIter;
	}

	if (pseudoState)
	{
		result[2] = kPI - result[2];
		result[3] = -result[3];
	}

	mean = result;
	return eNoError;
}

struct KozaiIzsakElements
{
	A_DEF_POD_ITERABLE(double)
	double r_ = 0.0;
	double rdot_ = 0.0;
	double p_ = 0.0;
	double u_ = 0.0;
	double i_ = 0.0;
	double raan_ = 0.0;
};

void kozaiIzsakShortPeriod(
	const KozaiIzsakElements& elements,
	double gm,
	double j2,
	double re,
	KozaiIzsakElements& delta
)
{
	const double r = elements.r_;
	const double rdot = elements.rdot_;
	const double p = elements.p_;
	const double u = elements.u_;
	const double inc = elements.i_;

	const double eSinF = rdot * sqrt(p / gm);
	const double eCosF = p / r - 1.0;
	const double e2 = eSinF * eSinF + eCosF * eCosF;
	const double e = sqrt(e2);
	const double eta = sqrt(1.0 - e2);
	double f = atan2(eSinF, eCosF);
	const double cosf = cos(f);
	const double sinf = sin(f);
	const double meanAnom = aTrueToMean(f, e);
	const double onePlusECosF = 1.0 + e * cosf;
	const double onePlusEta = 1.0 + eta;
	const double sin2u = sin(2.0 * u);
	const double cos2u = cos(2.0 * u);
	const double fMinusM = aNormalizeAngleNegPiToPi(f - meanAnom);

	const double k = j2 * re * re;
	const double cosi = cos(inc);
	const double sini = sin(inc);
	const double cosi2 = cosi * cosi;
	const double sini2 = sini * sini;
	const double threeCosI2Minus1 = 3.0 * cosi2 - 1.0;

	delta.r_ = -k / (4.0 * p) * (
		threeCosI2Minus1 * (2.0 * eta / onePlusECosF
			+ e * cosf / onePlusEta + 1.0)
		- sini2 * cos2u);

	delta.rdot_ = k * sqrt(gm) / (4.0 * p * p * sqrt(p)) * (
		threeCosI2Minus1 * e * sinf
			* (eta + onePlusECosF * onePlusECosF / onePlusEta)
		- 2.0 * sini2 * onePlusECosF * onePlusECosF * sin2u);

	delta.u_ = -k / (8.0 * p * p) * (
		6.0 * (1.0 - 5.0 * cosi2) * fMinusM
		+ 4.0 * ((1.0 - 6.0 * cosi2)
			+ (1.0 - 3.0 * cosi2) / onePlusEta) * e * sinf
		+ (1.0 - 3.0 * cosi2) / onePlusEta * e * e * sin(2.0 * f)
		+ 2.0 * (5.0 * cosi2 - 2.0) * e * sin(2.0 * u - f)
		+ (7.0 * cosi2 - 1.0) * sin2u
		+ 2.0 * cosi2 * e * sin(2.0 * u + f));

	const double g1Factor = (3.0 + 4.0 * e * cosf) * cos2u
		+ 2.0 * e * sinf * sin2u;
	delta.p_ = k * sini2 / (2.0 * p) * g1Factor;
	delta.i_ = k * sini * cosi / (4.0 * p * p) * g1Factor;
	delta.raan_ = k * cosi / (4.0 * p * p) * (
		(3.0 + 4.0 * e * cosf) * sin2u
		- 2.0 * e * sinf * cos2u
		- 6.0 * (fMinusM + e * sinf));
}

void keplerianToKozaiIzsak(
	const KeplerianElementsM& elements,
	double gm,
	KozaiIzsakElements& state
)
{
	const double a = elements[0];
	const double e = elements[1];
	const double inc = elements[2];
	const double raan = elements[3];
	const double argper = elements[4];
	const double meanAnom = elements[5];
	const double eta2 = 1.0 - e * e;

	const double p = a * eta2;
	const double f = aMeanToTrue(meanAnom, e, 1e-12);
	state.r_ = p / (1.0 + e * cos(f));
	state.rdot_ = sqrt(gm / p) * e * sin(f);
	state.p_ = p;
	state.u_ = argper + f;
	state.i_ = inc;
	state.raan_ = raan;
}


void kozaiIzsakToKeplerian(
	const KozaiIzsakElements& state,
	double gm,
	KeplerianElementsM& elements
)
{
	const double r = state.r_;
	const double rdot = state.rdot_;
	const double p = state.p_;
	const double u = state.u_;
	const double inc = state.i_;
	const double raan = state.raan_;

	const double eSinF = rdot * sqrt(p / gm);
	const double eCosF = p / r - 1.0;
	const double e2 = eSinF * eSinF + eCosF * eCosF;

	const double e = sqrt(e2);
	double f = atan2(eSinF, eCosF);

	elements[0] = p / (1.0 - e2);
	elements[1] = e;
	elements[2] = inc;
	elements[3] = raan;
	elements[4] = u - f;
	elements[5] = aTrueToMean(f, e);
}


double kozaiIzsakStepNorm(
	const KozaiIzsakElements& step,
	const KozaiIzsakElements& current,
	double gm
)
{
	const double p = current.p_;
	const double rScale = std::max(std::abs(current.r_), 1.0);
	const double velocityScale = std::max(sqrt(gm / p), 1e-300);
	double norm = std::abs(step.r_) / rScale;
	norm = std::max(norm, std::abs(step.rdot_) / velocityScale);
	norm = std::max(norm, std::abs(step.p_) / std::max(std::abs(p), 1e-300));
	norm = std::max(norm, std::abs(aNormalizeAngleNegPiToPi(step.u_)));
	norm = std::max(norm, std::abs(step.i_));
	norm = std::max(norm, std::abs(aNormalizeAngleNegPiToPi(step.raan_)));
	return norm;
}

} // namespace


/// @note 代码实现来自 GMAT
errc_t aBrouwerMeanLongToOsculating(
    const MeanElements& blml, 
    double j2, double j3, double j4, double j5,
    double re,
    KeplerianElementsM& osc
)
{
	int pseudostate = 0;

	double	   ae		 = 1.0;
	double     smadp    = blml[0] / re; 
	double     eccdp    = blml[1];
	double     incdp    = blml[2]; 
	double     raandp   = blml[3]; 
	double     aopdp    = blml[4]; 
	double     meanAnom = blml[5];  
	
	if (incdp > 175.0_deg)
	{
		incdp = kPI -incdp; // INC = 180 - INC
		raandp = -raandp;   // RAAN = -RAAN
		pseudostate = 1;
	}
	// negative eccentricity aviodance lines
	if (eccdp > 0.99)
	{
		aError(_("偏心率应当小于 1"));
        return eErrorInvalidParam;
	}
	
	if (blml[2] > 180_deg)
	{
		aError(_("倾角应当小于 180 °"));
		return eErrorInvalidParam;
	}

    if (A_UNLIKELY(j2 == 0.0))
    {
        if (A_LIKELY(j3 == 0.0 && j4 == 0.0 && j5 == 0.0))
        {
            // 无带谐摄动，输入平根数即为密切根数
            osc = blml;
            return eNoError;
        }
        // 当前实现通过 gmp3/gmp2 等比值计算高阶项，J2 为零时无法处理
        aError(_("J2 为零时暂不支持非零的 J3、J4、J5"));
        return eErrorInvalidParam;
    }
    
    double    bk2=(1.0/2.0)*(j2*ae*ae);
    double    bk3=-j3*pow(ae,3.0);
    double    bk4=-(3.0/8.0)*j4*pow(ae,4.0);
    double    bk5=-j5*pow(ae,5.0);
    double    eccdp2=eccdp*eccdp;
    double    cn2=1.0-eccdp2;
    double    cn=sqrtSafe(cn2);
    double    gm2=bk2/pow(smadp,2.0);
    double    gmp2=gm2/(cn2*cn2);
    double    gm4=bk4/pow(smadp,4.0);
    double    gmp4=gm4/pow(cn,8.0);
    double    theta=cos(incdp);
    double    theta2=theta*theta;
    double    theta4=theta2*theta2;

	double    gm3=bk3/pow(smadp,3.0);
    double    gmp3=gm3/(cn2*cn2*cn2);
    double    gm5=bk5/pow(smadp,5.0);
    double    gmp5=gm5/pow(cn,10.0);
	
    double    g3dg2=gmp3/gmp2;
    double    g4dg2=gmp4/gmp2;
    double    g5dg2=gmp5/gmp2;

	double    sinMADP=sin(meanAnom);
    double    cosMADP=cos(meanAnom);
    double    sinraandp=sin(raandp);
    double    cosraandp=cos(raandp);
	
//-------------------------------------I
// COMPUTE TRUE ANOMALY(DOUBLE PRIMED) I
//-------------------------------------I
    // Need to loosen tolerance to 1e-12 for GMT-4446 fix (LOJ: 2014.03.18)
    //double	tadp		= aMeanToTrue(meanAnom, eccdp, 0.5E-15);
    double	  tadp		= aMeanToTrue(meanAnom, eccdp, 1e-12);
    const double fMinusM = aNormalizeAngleNegPiToPi(tadp - meanAnom);
    
	double	  rp		= smadp*(1.0-eccdp*eccdp)/(1.0 + eccdp*cos(tadp));
	double	  adr		= smadp/rp;
    double    sinta=sin(tadp);
    double    costa=cos(tadp);
    double    cs2gta=cos(2.0*aopdp+2.0*tadp);
    double    adr2=adr*adr;
    double    adr3=adr2*adr;
    double    costa2=costa*costa;
	
    double    a1=((1.0/8.0)*gmp2*cn2)*(1.0-11.0*theta2-((40.0*theta4)/(1.0-5.0*theta2)));
    double    a2=((5.0/12.0)*g4dg2*cn2)*(1.0-((8.0*theta4)/(1.0-5.0*theta2))-3.0*theta2);
    double    a3=g5dg2*((3.0*eccdp2)+4.0);
    double    a4=g5dg2*(1.0-(24.0*theta4)/(1.0-5.0*theta2)-9.0*theta2);
    double    a5=(g5dg2*(3.0*eccdp2+4.0))*(1.0-(24.0*theta4)/(1.0-5.0*theta2)-9.0*theta2);
    double    a6=g3dg2*(1.0/4.0);
    double    sinI=sin(incdp);
    double    a10=cn2*sinI;
    double    a7=a6*a10;
    double    a8p=g5dg2*eccdp*(1.0-(16.0*theta4)/(1.0-5.0*theta2)-5.0*theta2);
    double    a8=a8p*eccdp;
	
    double    b13=eccdp*(a1-a2);
    double    b14=a7+(5.0/64.0)*a5*a10;
    double    b15=a8*a10*(35.0/384.0); 

    double    a11=2.0+eccdp2;
    double    a12=3.0*eccdp2+2.0;
    double    a13=theta2*a12;
    double    a14=(5.0*eccdp2+2.0)*(theta4/(1.0-5.0*theta2));
    double    a17=theta4/((1.0-5.0*theta2)*(1.0-5.0*theta2));
    double    a15=(eccdp2*theta4*theta2)/((1.0-5.0*theta2)*(1.0-5.0*theta2));
    double    a16=theta2/(1.0-5.0*theta2);
    double    a18=eccdp*sinI;
    double    a19=a18/(1.0+cn);
    double    a21=eccdp*theta;
    double    a22=eccdp2*theta;
    double    sinI2=sin(incdp/2.0);
    double    cosI2=cos(incdp/2.0);
    double    tanI2=tan(incdp/2.0);
    double    a26=16.0*a16+40.0*a17+3.0;
    double    a27=a22*(1.0/8.0)*(11.0+200.0*a17+80.0*a16);
	
    double    b1=cn*(a1-a2)-((a11-400.0*a15-40.0*a14-11.0*a13)*(1.0/16.0)+(11.0+200.0*a17+80.0*a16)*a22*(1.0/8.0))*gmp2+((-80.0*a15-8.0*a14-3.0*a13+a11)*(5.0/24.0)+(5.0/12.0)*a26*a22)*g4dg2;
    double    b2=a6*a19*(2.0+cn-eccdp2)+(5.0/64.0)*a5*a19*cn2-(15.0/32.0)*a4*a18*cn*cn2+((5.0/64.0)*a5+a6)*a21*tanI2+(9.0*eccdp2+26.0)*(5.0/64.0)*a4*a18+(15.0/32.0)*a3*a21*a26*sinI*(1.0-theta);
    double    b3=((80.0*a17+5.0+32.0*a16)*a22*sinI*(theta-1.0)*(35.0/576.0)*g5dg2*eccdp)-((a22*tanI2+(2.0*eccdp2+3.0*(1.0-cn2*cn))*sinI)*(35.0/1152.0)*a8p);
    double    b4=cn*eccdp*(a1-a2);
    double    b5=((9.0*eccdp2+4.0)*a10*a4*(5.0/64.0)+a7)*cn;
    double    b6=(35.0/384.0)*a8*cn2*cn*sinI;
    double    b7=((cn2*a18)/(1.0-5.0*theta2))*((1.0/8.0)*gmp2*(1.0-15.0*theta2)+(1.0-7.0*theta2)*g4dg2*(-(5.0/12.0)));
    double    b8=(5.0/64.0)*(a3*cn2*(1.0-9.0*theta2-(24.0*theta4/(1.0-5.0*theta2))))+a6*cn2;
    double    b9=a8*(35.0/384.0)*cn2;
    double    b10=sinI*(a22*a26*g4dg2*(5.0/12.0)-a27*gmp2);
    double    b11=a21*(a5*(5.0/64.0)+a6+a3*a26*(15.0/32.0)*sinI*sinI);
    double    b12=-((80.0*a17+32.0*a16+5.0)*(a22*eccdp*sinI*sinI*(35.0/576.0)*g5dg2)+(a8*a21*(35.0/1152.0)));
	
//----------------------------I
// COMPUTE (SEMI-MAJOR AXIS)  I
//----------------------------I
    double    sma=smadp*(1.0+gm2*((3.0*theta2-1.0)*(eccdp2/(cn2*cn2*cn2))*(cn+(1.0/(1.0+cn)))+((3.0*theta2-1.0)/(cn2*cn2*cn2))*(eccdp*costa)*(3.0+3.0*eccdp*costa+eccdp2*costa2)+3.0*(1.0-theta2)*adr3*cs2gta));
    double    sn2gta=sin(2.0*aopdp+2.0*tadp);
    double    snf2gd=sin(2.0*aopdp+tadp);
    double    csf2gd=cos(2.0*aopdp+tadp);
    double    sn2gd=sin(2.0*aopdp);
    double    cs2gd=cos(2.0*aopdp);
    double    sin3gd=sin(3.0*aopdp);
    double    cs3gd=cos(3.0*aopdp);
    double    sn3fgd=sin(3.0*tadp+2.0*aopdp);
    double    cs3fgd=cos(3.0*tadp+2.0*aopdp);
    double    sinGD=sin(aopdp);
    double    cosGD=cos(aopdp);
	
//------------------------I
// COMPUTE (L+G+H) PRIMED I
//------------------------I
	double	bisubc = pow((1.0-5.0*theta2),-2.0)*((25.0*theta4*theta)*(gmp2*eccdp2));
    double	blghp;
	double    eccdpdl;
	double    dltI;
	double    sinDH;
	double    dlt1e;
	if (std::abs(bisubc) >= 0.001)
	{	// modifications for critical inclination
		aWarning(_("平倾角接近临界倾角(63或117度)，可能会导致计算不准确"));
		dlt1e = 0.0;
		// 抑制长周期修正时保留未修正的平经度
		blghp = raandp + aopdp + meanAnom;
		eccdpdl= 0.0;
		dltI = 0.0;
		sinDH = 0.0;
	} 
	else
	{
		blghp=raandp+aopdp+meanAnom+b3*cs3gd+b1*sn2gd+b2*cosGD;
		
		dlt1e=b14*sinGD+b13*cs2gd-b15*sin3gd;
		eccdpdl=b4*sn2gd-b5*cosGD+b6*cs3gd-(1.0/4.0)*cn2*cn*gmp2*(2.0*(3.0*theta2-1.0)*(adr2*cn2+adr+1.0)*sinta+3.0*(1.0-theta2)*((-adr2*cn2-adr+1.0)*snf2gd+(adr2*cn2+adr+(1.0/3.0))*sn3fgd));
		dltI=(1.0/2.0)*theta*gmp2*sinI*(eccdp*cs3fgd+3.0*(eccdp*csf2gd+cs2gta))-(a21/cn2)*(b8*sinGD+b7*cs2gd-b9*sin3gd);
		sinDH=(1.0/cosI2)*((1.0/2.0)*(b12*cs3gd+b11*cosGD+b10*sn2gd-((1.0/2.0)*gmp2*theta*sinI*(6.0*(eccdp*sinta+fMinusM)-(3.0*(sn2gta+eccdp*snf2gd)+eccdp*sn3fgd)))));
	}
    
//-----------------I
// COMPUTE (L+G+H) I
//-----------------I
	double    blgh=blghp+((1.0/(cn+1.0))*(1.0/4.0)*eccdp*gmp2*cn2*(3.0*(1.0-theta2)*(sn3fgd*((1.0/3.0)+adr2*cn2+adr)+snf2gd*(1.0-(adr2*cn2+adr)))+2.0*sinta*(3.0*theta2-1.0)*(adr2*cn2+adr+1.0)))
            +gmp2*(3.0/2.0)*((-2.0*theta-1.0+5.0*theta2)*(eccdp*sinta+fMinusM))+(3.0+2.0*theta-5.0*theta2)*(gmp2*(1.0/4.0)*(eccdp*sn3fgd+3.0*(sn2gta+eccdp*snf2gd)));
    
    double    dlte=dlt1e+((1.0/2.0)*cn2*((3.0*(1.0/(cn2*cn2*cn2))*gm2*(1.0-theta2)*cs2gta*(3.0*eccdp*costa2+3.0*costa+eccdp2*costa*costa2+eccdp))
            -(gmp2*(1.0-theta2)*(3.0*csf2gd+cs3fgd))+(3.0*theta2-1.0)*gm2*(1.0/(cn2*cn2*cn2))*(eccdp*cn+(eccdp/(1.0+cn))+3.0*eccdp*costa2+3.0*costa+eccdp2*costa*costa2)));
    double    eccdpdl2=eccdpdl*eccdpdl;
    double    eccdpde2=(eccdp+dlte)*(eccdp+dlte);

//-------------------------I
// COMPUTE ECC             I
//-------------------------I
    double    ecc=sqrt(eccdpdl2+eccdpde2);
    double    sinDH2=sinDH*sinDH;
    double    squar=(dltI*cosI2*(1.0/2.0)+sinI2)*(dltI*cosI2*(1.0/2.0)+sinI2);
    double    sqrI=sqrt(sinDH2+squar);
	
//--------------------------I
// COMPUTE (INCLINATION) I
//--------------------------I
    double    inc=2*asinSafe(sqrI);
	
//-------------------------I
// COMPUTE (MEAN ANOMALY), (LONGITUDE OF ASCENDING NODE) and (ARGUMENT  OF PERIGEE) I
//-------------------------I
	double ma;
	double	raan;
	double	aop;
	if (ecc <= 1.0E-11)
	{
		aop=0.0;
		if (inc <= 1.0E-7) 
		{    
			raan=0.0;
			ma = blgh;
		} 
			else
		{
			double    arg1=sinDH*cosraandp+sinraandp*((1.0/2.0)*dltI*cosI2+sinI2);
			double    arg2=cosraandp*((1.0/2.0)*dltI*cosI2+sinI2)-(sinDH*sinraandp);
			raan=atan2(arg1,arg2);
			ma = blgh-aop-raan;
		}
	} 
	else
	{
		double    arg1=eccdpdl*cosMADP+(eccdp+dlte)*sinMADP;
		double    arg2=(eccdp+dlte)*cosMADP-(eccdpdl*sinMADP);
		ma = atan2(arg1,arg2);
		
		if (inc <= 1.0E-7) 
		{    
			raan=0.0;
			aop = blgh - raan - ma;
		} 
			else
		{
			double    arg1=sinDH*cosraandp+sinraandp*((1.0/2.0)*dltI*cosI2+sinI2);
			double    arg2=cosraandp*((1.0/2.0)*dltI*cosI2+sinI2)-(sinDH*sinraandp);
			raan=atan2(arg1,arg2);
			aop = blgh - ma - raan;
		}
	}


    raan = aNormalizeAngle0To2Pi(raan);
    aop  = aNormalizeAngle0To2Pi(aop);
	ma   = aNormalizeAngle0To2Pi(ma);


	osc[0]	=	sma*re;
	osc[1]	=	ecc;
	osc[2]	=	inc;
	osc[3]	=	raan;
	osc[4]	=	aop;
	osc[5]	=	ma;

	if (pseudostate != 0)
	{
		osc[2] = kPI - osc[2];
		osc[3] = kTwoPI - osc[3];
	}
	return eNoError;
}

/// @note 代码实现来自 GMAT
errc_t aBrouwerMeanShortToOsculating(
    const MeanElements& blms,
    double j2,
    double re,
    KeplerianElementsM& osc
)
{
	// double	 ae		 = 1.0;
	double     smap    = blms[0] / re; 
	double     eccp    = blms[1];
	double     incp    = blms[2]; 
	double     raanp   = blms[3]; 
	double     aopp    = blms[4]; 
	double     meanAnom= blms[5];  
	
   	if ((incp < 0.0) || (incp > 180_deg))
	{
		aError(_("平倾角必须在0到180度之间"));
        return eErrorInvalidParam;
	}

	if (eccp < 0.0)
	{
		eccp=-1.0*eccp;
		meanAnom= meanAnom - kPI;
		aopp= aopp + kPI;
		aWarning(_("偏心率为负数，远拱点将被当作近拱点"));
	}
	if (eccp > 0.99)
	{
		aError(_("偏心率必须小于 1"));
        return eErrorInvalidParam;
	}
	int pseudostate=0;

	if (incp > 175.0_deg)
	{
		incp = kPI - incp;// INC = 180 - INC
		raanp = -raanp; // RAAN = -RAAN
		pseudostate = 1;
	}

	double	eta		= sqrtSafe(1.0-pow(eccp,2.0));
	double	theta	= cos(incp);
	double	p		= smap*pow(eta,2.0);
	double	k2		= 1.0/2.0*j2; // pow(ae,2) = 0 ?? wierd  
	double	gm2		= k2/pow(smap,2.0);
	double	gm2p	= gm2/pow(eta,4.0);

	double	tap		= aMeanToTrue(meanAnom, eccp, 1.0E-8);
	const double fMinusM = aNormalizeAngleNegPiToPi(tap - meanAnom);

	double	rp		= p/(1.0 + eccp*cos(tap));
	double	adr		= smap/rp;
	
	double	sma1	=	smap + smap*gm2*((pow(adr,3.0)-1.0/pow(eta,3.0))*(-1.0+3.0*pow(theta,2.0))+3.0*(1.0-pow(theta,2.0))*pow(adr,3.0)*cos(2.0*aopp+2.0*tap));
	
	double	decc	=	pow(eta,2.0)/2.0*((3.0*(1.0/pow(eta,6.0))*gm2*(1.0-pow(theta,2.0))*cos(2.0*aopp+2.0*tap)*(3.0*eccp*pow(cos(tap),2.0)+3.0*cos(tap)+pow(eccp,2.0)*pow(cos(tap),3.0)+eccp))
						- gm2p*(1.0-pow(theta,2.0))*(3.0*cos(2.0*aopp+tap)+cos(3.0*tap+2.0*aopp))+(3.0*pow(theta,2.0)-1.0)*gm2/pow(eta,6.0)*(eccp*eta+eccp/(1+eta)+3.0*eccp*pow(cos(tap),2.0)
						+ 3.0*cos(tap)+pow(eccp,2.0)*pow(cos(tap),3.0)));
      
	double	dinc	=	gm2p/2.0*theta*sin(incp)*(3.0*cos(2.0*aopp+2.0*tap)+3.0*eccp*cos(2.0*aopp+tap)+eccp*cos(2.0*aopp+3.0*tap));

	double	draan	=	-gm2p/2.0*theta*(6.0*(fMinusM+eccp*sin(tap)) - 3.0*sin(2.0*aopp+2.0*tap) - 3.0*eccp*sin(2.0*aopp+tap) - eccp*sin(2.0*aopp+3.0*tap));
	
	double	aop1	=	aopp+ 3.0*j2/2.0/pow(p,2.0)*((2.0-5.0/2.0*pow(sin(incp),2.0))*(fMinusM+eccp*sin(tap)) 
						+ (1.0-3.0/2.0*pow(sin(incp),2.0))*(1.0/eccp*(1.0-1.0/4.0*pow(eccp,2.0))*sin(tap)+1.0/2.0*sin(2.0*tap)+eccp/12.0*sin(3.0*tap)) 
						- 1.0/eccp*(1.0/4.0*pow(sin(incp),2.0) + (1.0/2.0-15.0/16.0*pow(sin(incp),2.0))*pow(eccp,2.0))*sin(tap+2.0*aopp) 
						+ eccp/16.0*pow(sin(incp),2.0)*sin(tap-2.0*aopp) -1.0/2.0*(1.0-5.0/2.0*pow(sin(incp),2.0))*sin(2.0*tap+2.0*aopp) 
						+ 1.0/eccp*(7.0/12.0*pow(sin(incp),2.0)-1.0/6.0*(1.0-19.0/8.0*pow(sin(incp),2.0))*pow(eccp,2.0))*sin(3.0*tap+2.0*aopp) 
					    + 3.0/8.0*pow(sin(incp),2.0)*sin(4.0*tap+2.0*aopp) + eccp/16.0*pow(sin(incp),2.0)*sin(5.0*tap+2.0*aopp));
	
	double	ma1		=	meanAnom + 3.0*j2*eta/2.0/eccp/pow(p,2)*(-(1.0-3.0/2.0*pow(sin(incp),2.0))*((1.0-pow(eccp,2.0)/4.0)*sin(tap)+eccp/2.0*sin(2.0*tap)+pow(eccp,2.0)/12.0*sin(3.0*tap)) 
						+ pow(sin(incp),2.0)*(1.0/4.0*(1.0+5.0/4.0*pow(eccp,2.0))*sin(tap+2.0*aopp)-pow(eccp,2.0)/16.0*sin(tap-2.0*aopp) -7.0/12.0*(1.0-pow(eccp,2.0)/28.0)*sin(3.0*tap+2.0*aopp) 
						-3.0*eccp/8.0*sin(4.0*tap+2.0*aopp)-pow(eccp,2.0)/16.0*sin(5.0*tap+2.0*aopp)));
	
	double	lgh		=	raanp+aopp+meanAnom+gm2p/4.0*(6.0*(-1.0-2.0*theta+5.0*pow(theta,2.0))*(fMinusM+eccp*sin(tap)) 
						+ (3.0 + 2.0*theta- 5.0*pow(theta,2.0))*(3.0*sin(2.0*aopp+2.0*tap)+3.0*eccp*sin(2.0*aopp+tap)+eccp*sin(2.0*aopp+3.0*tap))) 
						+ gm2p/4.0*pow(eta,2.0)/(eta+1.0)*eccp*(3.0*(1.0-pow(theta,2.0))*(sin(3.0*tap+2.0*aopp)*(1.0/3.0+pow(adr,2.0)*pow(eta,2.0)+adr)
						+ sin(2.0*aopp+tap)*(1.0-pow(adr,2.0)*pow(eta,2.0)-adr))+2.0*sin(tap)*(3.0*pow(theta,2.0)-1.0)*(1.0+pow(adr,2.0)*pow(eta,2.0)+adr));



	double	eccpdl	=	-pow(eta,3.0)/4.0*gm2p*(2.0*(-1.0+3.0*pow(theta,2.0))*(pow(adr,2.0)*pow(eta,2.0)+adr+1.0)*sin(tap) 
						+ 3.0*(1.0-pow(theta,2.0))*((-pow(adr,2.0)*pow(eta,2.0)-adr+1.0)*sin(2.0*aopp+tap) + (pow(adr,2.0)*pow(eta,2.0)+adr+1.0/3.0)*sin(2.0*aopp+3.0*tap)));
	double	ecosl	=	(eccp+decc)*cos(meanAnom)-eccpdl*sin(meanAnom);
	double	esinl	=	(eccp+decc)*sin(meanAnom)+eccpdl*cos(meanAnom);
	double	ecc1	=	sqrt(pow(ecosl,2.0)+pow(esinl,2.0));
	if (ecc1 < 1.0E-11)
	{
		ma1=0.0;
	} else
	{
		ma1=atan2(esinl,ecosl);
	}

	double	sinhalfisinh	=	(sin(0.5*incp)+cos(0.5*incp)*0.5*dinc)*sin(raanp)+1.0/2.0*sin(incp)/cos(incp/2.0)*draan*cos(raanp);
	double	sinhalficosh	=	(sin(0.5*incp)+cos(0.5*incp)*0.5*dinc)*cos(raanp)-1.0/2.0*sin(incp)/cos(incp/2.0)*draan*sin(raanp);
	double	inc1;
	if (sqrt(pow(sinhalfisinh,2.0)+pow(sinhalficosh,2.0)) > 1.0)
	{
		inc1 =	2.0*asin(1);
	}
	else if (sqrt(pow(sinhalfisinh,2.0)+pow(sinhalficosh,2.0)) < -1.0)
	{
		
		inc1 =	2.0*asin(-1.0);
	}
	else
	{
		inc1 =	2.0*asin(sqrt(pow(sinhalfisinh,2.0)+pow(sinhalficosh,2.0)));
	}
    double raan1;

	if ((inc1 ==0.0) || (inc1 == 180.0))
	{
		raan1=0.0;
		aop1=lgh-ma1-raan1;
	} else 
	{
		raan1=atan2(sinhalfisinh,sinhalficosh);
		if (raan1 < 0.0)
		{
			raan1 = raan1 + kTwoPI;
		}
		aop1=lgh-ma1-raan1;
	}

	raan1 = aNormalizeAngle0To2Pi(raan1);
	aop1  = aNormalizeAngle0To2Pi(aop1);
	ma1   = aNormalizeAngle0To2Pi(ma1);

	osc[0]	=	sma1*re;
	osc[1]	=	ecc1;
	osc[2]	=	inc1;
	osc[3]	=	raan1;
	osc[4]	=	aop1;
	osc[5]	=	ma1;
		
	if (pseudostate != 0)
	{
		osc[2] = kPI - osc[2];
		osc[3] = kTwoPI - osc[3];
	}
	
    return eNoError;
}


errc_t aKozaiIzsakMeanToOsculating(
    const MeanElements& mean, 
	double gm,
    double j2,
    double re,
    KeplerianElementsM& osc
)
{
	double a = mean[0];
	double e = mean[1];
	double inc = mean[2];
	double raan = mean[3];
	double argper = mean[4];
	double meanAnom = mean[5];

	if (e < 0.0 || e >= 1.0)
	{
		aError(_("偏心率必须在 [0, 1) 范围内"));
		return eErrorInvalidParam;
	}
	if (inc < 0.0 || inc > kPI)
	{
		aError(_("平倾角必须在0到180度之间"));
		return eErrorInvalidParam;
	}

	// Izsák (1963), pp.559-560的 Hill 正则变量 (rdot, G, H; r, u, h)
	// 其中 G = sqrt(mu*p)、H = G*cos(i)、h = Omega
	// 以下使用其等价参数化 (r, rdot, p, u, i, Omega)
	// 先由平开普勒根数计算平根数对应的 r, rdot, p, u
	double cosi = cos(inc);
	double sini = sin(inc);
	double cosi2 = cosi * cosi;
	double sini2 = sini * sini;
	double eta2 = 1.0 - e * e;
	double eta = sqrt(eta2);
	double p = a * eta2;
	double f = aMeanToTrue(meanAnom, e, 1e-12);
	double sinf = sin(f);
	double cosf = cos(f);
	double onePlusECosF = 1.0 + e * cosf;
	double r = p / onePlusECosF;
	double rdot = sqrt(gm / p) * e * sinf;
	double u = argper + f;
	double sin2u = sin(2.0 * u);
	double cos2u = cos(2.0 * u);
	double fMinusM = aNormalizeAngleNegPiToPi(f - meanAnom);

	double k = j2 * re * re;
	double onePlusEta = 1.0 + eta;
	double threeCosI2Minus1 = 3.0 * cosi2 - 1.0;

	// 由 Izsák (1963), p.560 Eq. (5) 的确定函数 S1 得到一阶 J2 短周期摄动
	// 其中 δr、δrdot、δu 根据论文 Eq. (4) 计算
	// δp、δi、δΩ 根据 p=G^2/mu、H=G*cos(i)、h=Omega 的定义和 Eq. (1) 的正则摄动关系导出
	// 等价结果亦见 Kozai 1959, Eq. (10) 和 Lara 2015, Eqs. (21)-(24)
	double deltaR = -k / (4.0 * p) * (
		threeCosI2Minus1 * (2.0 * eta / onePlusECosF
			+ e * cosf / onePlusEta + 1.0)
		- sini2 * cos2u);

	double deltaRdot = k * sqrt(gm) / (4.0 * p * p * sqrt(p)) * (
		threeCosI2Minus1 * e * sinf
			* (eta + onePlusECosF * onePlusECosF / onePlusEta)
		- 2.0 * sini2 * onePlusECosF * onePlusECosF * sin2u);

	double deltaU = -k / (8.0 * p * p) * (
		6.0 * (1.0 - 5.0 * cosi2) * fMinusM
		+ 4.0 * ((1.0 - 6.0 * cosi2)
			+ (1.0 - 3.0 * cosi2) / onePlusEta) * e * sinf
		+ (1.0 - 3.0 * cosi2) / onePlusEta * e * e * sin(2.0 * f)
		+ 2.0 * (5.0 * cosi2 - 2.0) * e * sin(2.0 * u - f)
		+ (7.0 * cosi2 - 1.0) * sin2u
		+ 2.0 * cosi2 * e * sin(2.0 * u + f));

	// p1、i1 与 G1 = dS1/du 成正比；Omega1 来自 dS1/dH
	double g1Factor = (3.0 + 4.0 * e * cosf) * cos2u
		+ 2.0 * e * sinf * sin2u;
	double deltaP = k * sini2 / (2.0 * p) * g1Factor;
	double deltaI = k * sini * cosi / (4.0 * p * p) * g1Factor;
	double deltaRaan = k * cosi / (4.0 * p * p) * (
		(3.0 + 4.0 * e * cosf) * sin2u
		- 2.0 * e * sinf * cos2u
		- 6.0 * (fMinusM + e * sinf));

	double rOsc = r + deltaR;
	double rdotOsc = rdot + deltaRdot;
	double pOsc = p + deltaP;
	double uOsc = u + deltaU;
	double incOsc = inc + deltaI;
	double raanOsc = raan + deltaRaan;

	// 由密切的 (r, rdot, p, u, i, Omega) 恢复经典开普勒根数
	double eSinF = rdotOsc * sqrt(pOsc / gm);
	double eCosF = pOsc / rOsc - 1.0;
	double eOsc = std::hypot(eSinF, eCosF);
	double fOsc = atan2(eSinF, eCosF);
	double aOsc = pOsc / (1.0 - eOsc * eOsc);
	double argperOsc = uOsc - fOsc;
	double meanAnomOsc = aTrueToMean(fOsc, eOsc);

	osc[0] = aOsc;
	osc[1] = eOsc;
	osc[2] = incOsc;
	osc[3] = raanOsc;
	osc[4] = argperOsc;
	osc[5] = meanAnomOsc;
	return eNoError;
}


errc_t aOsculatingToBrouwerMeanLong(
    const MeanElements& osc,
    double j2, double j3, double j4, double j5,
    double re,
    KeplerianElementsM& bml
)
{
	auto forward = [=](const MeanElements& mean, KeplerianElementsM& osculating) {
		return aBrouwerMeanLongToOsculating(mean, j2, j3, j4, j5, re, osculating);
	};
	return osculatingToBrouwerMeanImpl(osc, forward, bml);
}


errc_t aOsculatingToBrouwerMeanShort(
    const MeanElements& osc,
    double j2,
    double re,
    KeplerianElementsM& bms
)
{
	auto forward = [=](const MeanElements& mean, KeplerianElementsM& osculating) {
		return aBrouwerMeanShortToOsculating(mean, j2, re, osculating);
	};
	return osculatingToBrouwerMeanImpl(osc, forward, bms);
}


errc_t aOsculatingToKozaiIzsakMean(
    const MeanElements& osc,
    double gm,
    double j2,
    double re,
    KeplerianElementsM& mean
)
{
	KozaiIzsakElements target;
    keplerianToKozaiIzsak(osc, gm, target);

	KozaiIzsakElements current = target;
	bool converged = false;
	for (int iteration = 0; iteration < kInverseMaxIterations; ++iteration)
	{
		KozaiIzsakElements delta;
		kozaiIzsakShortPeriod(current, gm, j2, re, delta);

		KozaiIzsakElements next = target - delta;
		KozaiIzsakElements step = next - current;

		const double stepNorm = kozaiIzsakStepNorm(step, current, gm);
		current = next;
		if (stepNorm < kInverseTolerance)
		{
			converged = true;
			break;
		}
	}

	if (!converged)
	{
		aError(_("由密切根数反算平根数未收敛"));
		return eErrorMaxIter;
	}

	KeplerianElementsM result;
	kozaiIzsakToKeplerian(current, gm, result);
	if (!(result[0] > 0.0) || result[1] < 0.0 || result[1] >= 1.0 || result[2] < 0.0 || result[2] > kPI)
	{
		aError(_("由密切根数反算平根数未收敛"));
		return eErrorMaxIter;
	}

	mean = result;
	return eNoError;
}


errc_t aBrouwerMeanLongToOsculating(
    const MeanElements& bml, 
    const CelestialBody& earth,
    KeplerianElementsM& osc
)
{
	double j2 = earth.getJ2();
	double j3 = earth.getJ3();
	double j4 = earth.getJ4();
	double j5 = earth.getJ5();
	double re = earth.getGravityRefDistance();
	return aBrouwerMeanLongToOsculating(bml, j2, j3, j4, j5, re, osc);
}


errc_t aBrouwerMeanShortToOsculating(
    const MeanElements& bms, 
    const CelestialBody& earth,
    KeplerianElementsM& osc
)
{
	double j2 = earth.getJ2();
	double re = earth.getGravityRefDistance();
	return aBrouwerMeanShortToOsculating(bms, j2, re, osc);
}


errc_t aKozaiIzsakMeanToOsculating(
    const MeanElements& mean, 
    const CelestialBody& earth,
    KeplerianElementsM& osc
)
{
	double gm = earth.getGM();
	double j2 = earth.getJ2();
	double re = earth.getGravityRefDistance();
	return aKozaiIzsakMeanToOsculating(mean, gm, j2, re, osc);
}



errc_t aOsculatingToBrouwerMeanLong(
    const MeanElements& osc, 
    const CelestialBody& earth,
    KeplerianElementsM& bml
)
{
	double j2 = earth.getJ2();
	double j3 = earth.getJ3();
	double j4 = earth.getJ4();
	double j5 = earth.getJ5();
	double re = earth.getGravityRefDistance();
	return aOsculatingToBrouwerMeanLong(osc, j2, j3, j4, j5, re, bml);
}


errc_t aOsculatingToBrouwerMeanShort(
    const MeanElements& osc, 
    const CelestialBody& earth,
    KeplerianElementsM& bms
)
{
	double j2 = earth.getJ2();
	double re = earth.getGravityRefDistance();
	return aOsculatingToBrouwerMeanShort(osc, j2, re, bms);
}


errc_t aOsculatingToKozaiIzsakMean(
    const MeanElements& osc, 
    const CelestialBody& earth,
    KeplerianElementsM& mean
)
{
	double gm = earth.getGM();
	double j2 = earth.getJ2();
	double re = earth.getGravityRefDistance();
	return aOsculatingToKozaiIzsakMean(osc, gm, j2, re, mean);
}


AST_NAMESPACE_END
