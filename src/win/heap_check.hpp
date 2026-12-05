#pragma once

namespace uagfx::win {

// 3.0.24-beta.150 (the exit crashes R-2UHBNM, R-SES5EP: a heap broken by the driver's teardown - since when not
// known): the heaps checked (HeapValidate) and told in the log, no memory taken meanwhile. `everyHeap` false: the
// driver's (msvcrt.dll's) and the process's, safe while the other threads run; true: every heap of the process (at its
// end, the other threads gone)
void logHeapCheck(const char* where, bool everyHeap);

}  // namespace uagfx::win
