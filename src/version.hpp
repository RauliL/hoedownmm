/* version.hpp - holds Hoedown's version */

#pragma once


/*************
 * CONSTANTS *
 *************/

#define HOEDOWN_VERSION "3.0.7"
#define HOEDOWN_VERSION_MAJOR 3
#define HOEDOWN_VERSION_MINOR 0
#define HOEDOWN_VERSION_REVISION 7


namespace hoedown {

/*************
 * FUNCTIONS *
 *************/

/* version: retrieve Hoedown's version numbers */
void version(int *major, int *minor, int *revision);

} // namespace hoedown
