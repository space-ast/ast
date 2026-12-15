#pragma once
#include "AstGlobal.h"
#ifdef AST_BUILD_LIB_GMAT
#    define AST_GMAT_API A_DECL_EXPORT
#else
#    define AST_GMAT_API A_DECL_IMPORT
#endif
#define AST_GMAT_CAPI A_DECL_EXTERN_C AST_GMAT_API