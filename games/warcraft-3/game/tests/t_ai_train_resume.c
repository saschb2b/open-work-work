#ifdef BZ_TESTS
#include "t_utils.h"

/* #2342. A thread asks again 0.1 seconds after the pass at 20. The Barracks is empty
 * for one frame, then busy again. Retail starts at 0, 20.10001 and 40.20001 seconds. */
TEST(wc3_ai_train_resume, the_first_pass_after_completion_can_train_again) {
    test_train_passes("test_ai_train_resume.ai", 0, 20100, 40200);
}
#endif
