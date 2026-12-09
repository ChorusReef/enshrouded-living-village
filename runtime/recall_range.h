#ifndef SOF_RECALL_RANGE_H
#define SOF_RECALL_RANGE_H

#define SOF_F7_RANGE_METRES 10u
#define SOF_RECALL_DEFAULT_METRES 25u
#define SOF_RECALL_EXPERIMENTAL_METRES 50u

static inline int sof_recall_range_valid(unsigned metres) {
    return metres == SOF_F7_RANGE_METRES || metres == SOF_RECALL_DEFAULT_METRES ||
           metres == SOF_RECALL_EXPERIMENTAL_METRES;
}

#endif
