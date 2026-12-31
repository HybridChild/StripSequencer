/* See device.h. */

#ifndef STRIPSEQ_TESTS_FAKE_ZEPHYR_DEVICETREE_H_
#define STRIPSEQ_TESTS_FAKE_ZEPHYR_DEVICETREE_H_

/* A property of node `chip` is a macro named after both, chip_color_mapping, and
 * an array expands to a braced list, as it does from a real devicetree. */
#define DT_PROP(node_id, prop) node_id##_##prop

#endif  /* STRIPSEQ_TESTS_FAKE_ZEPHYR_DEVICETREE_H_ */
