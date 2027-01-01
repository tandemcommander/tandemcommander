/* Tandem Commander, feature 573: libssh asks for this old header of OpenSSL; what it declared is in ec.h since OpenSSL 1.1, and the
   vendored OpenSSL does not carry it. */
#include <openssl/ec.h>
