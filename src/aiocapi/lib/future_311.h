// 3.11 is UNDER CONSTRUCTION - Vizonex

#ifndef __FUTURE_311_H__
#define __FUTURE_311_H__

/* Any comment with this format -> // needs removal when you 
 * are finished Look at other finished future_*.h headers if you are confused. */


#include <Python.h>
// Uncomment this when your done making your edits. It's the only
// Things that need keeping...
// This is incase you are writing from a different python version.
// #if (PY_MAJOR_VERSION == 3 && PY_MINOR_VERSION == 11)
//     #define CPYTHON_ASYNCIO_311
// #endif

/* Isolate to specific target version */
// #ifdef CPYTHON_ASYNCIO_311

#ifdef __cplusplus
extern "C" {
#endif

#include "state.h"
#include "pythoncapi_compat.h"

// Remeber to fill in the rest and cleanup this and other commnets.
// Another Important Tip: Use the mod_state pointer whever possible as a 
// speedboost. Missing or Undefined items can be redefined. Delete this commnet
// When the job is complete...

/***************************************************************************
 * Struct Definiations and Fields                                          *
 ***************************************************************************/

// fill these items in based on what is shown in refs/asyncio_311.h
// Same with functions if you need help look at the other headers
// As reference materials for figuring out how to bind scripts to here.

typedef struct {
    /* ... */
} FutureObj;

typedef struct {
    /* ... */
} TaskObj;


/***************************************************************************
 *  FUNCTIONS                                                              *
 ***************************************************************************/

// functions go here


#ifdef __cplusplus
}
#endif

/* Remeber to uncomment this too. */
// #endif /* CPYTHON_ASYNCIO_311 */

#endif /* __FUTURE_311_H__ */
