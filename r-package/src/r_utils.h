#pragma once

#include <R.h>
#include <Rinternals.h>

/*
 * Small helper for safe and balanced PROTECT/UNPROTECT handling.
 * 
 * Uso:
 *   VARSCULPT_R_BEGIN;
 *   SEXP out = VARSCULPT_R_PROTECT( Rf_allocVector(...) );
 *   VARSCULPT_R_RETURN(out);
 */

#define VARSCULPT_R_BEGIN int varsculpt_r_protect_count = 0;

#define VARSCULPT_R_PROTECT(x) \
    PROTECT(x);           \
    varsculpt_r_protect_count++; \
    x

#define VARSCULPT_R_RETURN(x)        \
    UNPROTECT(varsculpt_r_protect_count); \
    return (x);
