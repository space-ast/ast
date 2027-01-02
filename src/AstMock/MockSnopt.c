/// @file      MockSnopt.c
/// @brief     测试用的 SNOPT 动态库替身
/// @details   导出 SNOPT 求解器所需的函数表，并允许测试控制求解结果、选项错误和工作区大小。
/// @author    axel
/// @date      28.11.2025
/// @copyright 版权所有 (C) 2025-present, ast项目.

/// ast项目（https://github.com/space-ast/ast）
/// 本项目基于 Apache 2.0 开源许可证分发。
/// 许可证全文请见：
/// 
///    http://www.apache.org/licenses/LICENSE-2.0
/// 
/// 重要须知：
/// 软件按“现有状态”提供，无任何明示或暗示的担保条件。
/// 除非法律要求或书面同意，作者与贡献者不承担任何责任。
/// 使用本软件所产生的风险，需由您自行承担。


#include "AstGlobal.h"
#include <stdlib.h>

typedef long int integer;
typedef double   doublereal;
typedef long int ftnlen;
#ifdef __cplusplus
typedef int (*U_fp)(...);
#else
typedef int (*U_fp)();
#endif
typedef int (*My_fp)( integer *Status, integer *n,
       doublereal x[],     integer *needF, integer *neF,  doublereal F[],
       integer    *needG,  integer *neG,  doublereal G[],
       char       *cu,     integer *lencu,
       integer    iu[],    integer *leniu,
       doublereal ru[],    integer *lenru );

static integer    g_mockSnoptInfo = 1;
static integer    g_mockSnoptOptionError = 0;
static integer    g_mockSnoptIntValue = 0;
static doublereal g_mockSnoptRealValue = 0.0;
static integer    g_mockSnoptCallUsrFun = 1;
static integer    g_mockSnoptMinCw = 600;
static integer    g_mockSnoptMinIw = 700;
static integer    g_mockSnoptMinRw = 800;

AST_MOCK_CAPI
void aMockSnoptReset(void)
{
    g_mockSnoptInfo = 1;
    g_mockSnoptOptionError = 0;
    g_mockSnoptIntValue = 0;
    g_mockSnoptRealValue = 0.0;
    g_mockSnoptCallUsrFun = 1;
    g_mockSnoptMinCw = 600;
    g_mockSnoptMinIw = 700;
    g_mockSnoptMinRw = 800;
}

AST_MOCK_CAPI
void aMockSnoptSetInfo(integer info)
{
    g_mockSnoptInfo = info;
}

AST_MOCK_CAPI
void aMockSnoptSetOptionError(integer error)
{
    g_mockSnoptOptionError = error;
}

AST_MOCK_CAPI
void aMockSnoptSetCallUsrFun(integer enabled)
{
    g_mockSnoptCallUsrFun = enabled;
}

AST_MOCK_CAPI
void aMockSnoptSetWorkspace(integer cw, integer iw, integer rw)
{
    g_mockSnoptMinCw = cw;
    g_mockSnoptMinIw = iw;
    g_mockSnoptMinRw = rw;
}

AST_MOCK_CAPI
void snopta_(integer* start, integer* nf, integer* n,
    integer* nxname, integer* nfname, doublereal* objadd, integer* objrow,
    char* prob, My_fp usrfun, integer* iafun, integer* javar,
    integer* lena, integer* nea, doublereal* a, integer* igfun,
    integer* jgvar, integer* leng, integer* neg, doublereal* xlow,
    doublereal* xupp, char* xnames, doublereal* flow, doublereal* fupp,
    char* fnames, doublereal* x, integer* xstate, doublereal* xmul,
    doublereal* f, integer* fstate, doublereal* fmul, integer* inform__,
    integer* mincw, integer* miniw, integer* minrw, integer* ns,
    integer* ninf, doublereal* sinf, char* cu, integer* lencu, integer* iu,
    integer* leniu, doublereal* ru, integer* lenru, char* cw, integer* lencw,
    integer* iw, integer* leniw, doublereal* rw, integer* lenrw,
    ftnlen prob_len, ftnlen xnames_len, ftnlen fnames_len, ftnlen cu_len,
    ftnlen cw_len)
{
    (void)start;
    (void)nxname;
    (void)nfname;
    (void)objadd;
    (void)objrow;
    (void)prob;
    (void)iafun;
    (void)javar;
    (void)lena;
    (void)nea;
    (void)a;
    (void)igfun;
    (void)jgvar;
    (void)leng;
    (void)xlow;
    (void)xupp;
    (void)xnames;
    (void)flow;
    (void)fupp;
    (void)fnames;
    (void)xstate;
    (void)xmul;
    (void)fstate;
    (void)fmul;
    (void)mincw;
    (void)miniw;
    (void)minrw;
    (void)ns;
    (void)ninf;
    (void)sinf;
    (void)cw;
    (void)lencw;
    (void)iw;
    (void)leniw;
    (void)lenrw;
    (void)prob_len;
    (void)xnames_len;
    (void)fnames_len;
    (void)cu_len;
    (void)cw_len;

    if (g_mockSnoptCallUsrFun && usrfun)
    {
        integer status = 0;
        integer needF = 1;
        integer needG = 0;
        integer neF = *nf;
        integer neG = *neg;
        needG = neG > 0 ? 1 : 0;
        doublereal* derivatives = NULL;
        if (neG < 0)
        {
            *inform__ = -1;
            return;
        }
        if (neG > 0)
        {
            derivatives = (doublereal*)malloc((size_t)neG * sizeof(doublereal));
            if (!derivatives)
            {
                *inform__ = -1;
                return;
            }
        }
        usrfun(&status, n, x, &needF, &neF, f, &needG, &neG, derivatives,
               cu, lencu, iu, leniu, ru, lenru);
        free(derivatives);
    }

    if (*n > 0)
        x[0] = 1.0;
    if (*n > 1)
        x[1] = 0.0;
    *inform__ = g_mockSnoptInfo;
}

AST_MOCK_CAPI
void sninit_(integer* iPrint, integer* iSumm, char* cw,
    integer* lencw, integer* iw, integer* leniw,
    doublereal* rw, integer* lenrw, ftnlen cw_len)
{
    (void)iPrint;
    (void)iSumm;
    (void)cw;
    (void)lencw;
    (void)iw;
    (void)leniw;
    (void)rw;
    (void)lenrw;
    (void)cw_len;
}

AST_MOCK_CAPI
void sngeti_(char* buffer, integer* ivalue, integer* inform__,
    char* cw, integer* lencw, integer* iw,
    integer* leniw, doublereal* rw, integer* lenrw,
    ftnlen buffer_len, ftnlen cw_len)
{
    (void)buffer;
    (void)cw;
    (void)lencw;
    (void)iw;
    (void)leniw;
    (void)rw;
    (void)lenrw;
    (void)buffer_len;
    (void)cw_len;
    *inform__ = g_mockSnoptOptionError;
    if (*inform__ == 0)
        *ivalue = g_mockSnoptIntValue;
}

AST_MOCK_CAPI
void sngetr_(char* buffer, doublereal* ivalue, integer* inform__,
    char* cw, integer* lencw, integer* iw,
    integer* leniw, doublereal* rw, integer* lenrw,
    ftnlen buffer_len, ftnlen cw_len)
{
    (void)buffer;
    (void)cw;
    (void)lencw;
    (void)iw;
    (void)leniw;
    (void)rw;
    (void)lenrw;
    (void)buffer_len;
    (void)cw_len;
    *inform__ = g_mockSnoptOptionError;
    if (*inform__ == 0)
        *ivalue = g_mockSnoptRealValue;
}

AST_MOCK_CAPI
void snset_(char* buffer, integer* iprint, integer* isumm,
    integer* inform__, char* cw, integer* lencw,
    integer* iw, integer* leniw,
    doublereal* rw, integer* lenrw,
    ftnlen buffer_len, ftnlen cw_len)
{
    (void)buffer;
    (void)iprint;
    (void)isumm;
    (void)cw;
    (void)lencw;
    (void)iw;
    (void)leniw;
    (void)rw;
    (void)lenrw;
    (void)buffer_len;
    (void)cw_len;
    *inform__ = g_mockSnoptOptionError;
}

AST_MOCK_CAPI
void sngetc_(char* buffer, char* ivalue, integer* inform__,
    char* cw, integer* lencw, integer* iw,
    integer* leniw, doublereal* rw, integer* lenrw,
    ftnlen buffer_len, ftnlen ivalue_len, ftnlen cw_len)
{
    (void)buffer;
    (void)ivalue;
    (void)cw;
    (void)lencw;
    (void)iw;
    (void)leniw;
    (void)rw;
    (void)lenrw;
    (void)buffer_len;
    (void)ivalue_len;
    (void)cw_len;
    *inform__ = g_mockSnoptOptionError;
}

AST_MOCK_CAPI
void snseti_(char* buffer, integer* ivalue, integer* iprint,
    integer* isumm, integer* inform__, char* cw,
    integer* lencw, integer* iw, integer* leniw,
    doublereal* rw, integer* lenrw, ftnlen buffer_len,
    ftnlen cw_len)
{
    (void)buffer;
    (void)iprint;
    (void)isumm;
    (void)cw;
    (void)lencw;
    (void)iw;
    (void)leniw;
    (void)rw;
    (void)lenrw;
    (void)buffer_len;
    (void)cw_len;
    *inform__ = g_mockSnoptOptionError;
    if (*inform__ == 0)
        g_mockSnoptIntValue = *ivalue;
}

AST_MOCK_CAPI
void snsetr_(char* buffer, doublereal* rvalue, integer* iprint,
    integer* isumm, integer* inform__, char* cw,
    integer* lencw, integer* iw, integer* leniw,
    doublereal* rw, integer* lenrw, ftnlen buffer_len,
    ftnlen cw_len)
{
    (void)buffer;
    (void)iprint;
    (void)isumm;
    (void)cw;
    (void)lencw;
    (void)iw;
    (void)leniw;
    (void)rw;
    (void)lenrw;
    (void)buffer_len;
    (void)cw_len;
    *inform__ = g_mockSnoptOptionError;
    if (*inform__ == 0)
        g_mockSnoptRealValue = *rvalue;
}

AST_MOCK_CAPI
void snspec_(integer* ispecs, integer* inform__, char* cw,
    integer* lencw, integer* iw, integer* leniw,
    doublereal* rw, integer* lenrw, ftnlen cw_len)
{
    (void)ispecs;
    (void)cw;
    (void)lencw;
    (void)iw;
    (void)leniw;
    (void)rw;
    (void)lenrw;
    (void)cw_len;
    *inform__ = g_mockSnoptOptionError;
}

AST_MOCK_CAPI
void snmema_(integer* iexit, integer* nf, integer* n, integer* nxname,
    integer* nfname, integer* nea, integer* neg,
    integer* mincw, integer* miniw,
    integer* minrw, char* cw, integer* lencw, integer* iw,
    integer* leniw, doublereal* rw, integer* lenrw,
    ftnlen cw_len)
{
    (void)nf;
    (void)n;
    (void)nxname;
    (void)nfname;
    (void)nea;
    (void)neg;
    (void)cw;
    (void)lencw;
    (void)iw;
    (void)leniw;
    (void)rw;
    (void)lenrw;
    (void)cw_len;
    *iexit = 104;
    *mincw = g_mockSnoptMinCw;
    *miniw = g_mockSnoptMinIw;
    *minrw = g_mockSnoptMinRw;
}

AST_MOCK_CAPI
void snjac_(integer* inform__, integer* nf, integer* n, My_fp userfg,
    integer* iafun, integer* javar, integer* lena,
    integer* nea, doublereal* a, integer* igfun,
    integer* jgvar, integer* leng, integer* neg,
    doublereal* x, doublereal* xlow, doublereal* xupp,
    integer* mincw, integer* miniw,
    integer* minrw, char* cu, integer* lencu,
    integer* iu, integer* leniu, doublereal* ru,
    integer* lenru, char* cw, integer* lencw, integer* iw,
    integer* leniw, doublereal* rw, integer* lenrw,
    ftnlen cu_len, ftnlen cw_len)
{
    (void)nf;
    (void)n;
    (void)userfg;
    (void)iafun;
    (void)javar;
    (void)lena;
    (void)nea;
    (void)a;
    (void)igfun;
    (void)jgvar;
    (void)leng;
    (void)neg;
    (void)x;
    (void)xlow;
    (void)xupp;
    (void)mincw;
    (void)miniw;
    (void)minrw;
    (void)cu;
    (void)lencu;
    (void)iu;
    (void)leniu;
    (void)ru;
    (void)lenru;
    (void)cw;
    (void)lencw;
    (void)iw;
    (void)leniw;
    (void)rw;
    (void)lenrw;
    (void)cu_len;
    (void)cw_len;
    *inform__ = 0;
}
