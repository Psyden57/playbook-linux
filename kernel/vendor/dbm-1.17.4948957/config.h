/* config.h — minimal stand-in for the autotools-generated header.
 *
 * dbm.c includes "config.h" but uses nothing from it except, conditionally,
 * TRACE(); the upstream configure.ac sets no DB M feature macros that the
 * shipped 1.17.4948957 build relies on.  Keeping a checked-in stand-in lets the
 * library build without running autoreconf against a cross sysroot.
 */
#ifndef DBM_CONFIG_H
#define DBM_CONFIG_H

/* trace() is unconditionally available upstream via dbm's TRACE macro; the
 * shipped library carries the "dbm_helpers.c"/"dbm.c" strings it prints. */
#define DBM_TRACE_ENABLED 1

#endif /* DBM_CONFIG_H */
