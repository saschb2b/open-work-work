#include "test.h"
#include "client/client.h"
#include "common/options_controls.h"

TEST(client_hdr, defaults_use_real_display_peaks_and_recognize_the_pq_range) {
    T_STREQ(options_controls[OPTC_HDR].cvar, "r_hdr"); /* the Video page's checkbox */
    T_EQ(HDR_Peak(10000, 0), 1000);
    T_EQ(HDR_Peak(10000, 4000), 4000);
    T_EQ(HDR_Peak(1400, 0), 1400);
    T_EQ(HDR_Peak(400, 1400), 400);
    T_EQ(HDR_Peak(0, 1000), 0);
}
