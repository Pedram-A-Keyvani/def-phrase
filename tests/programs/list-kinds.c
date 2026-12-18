static inline int64_t f1(dl_value v0) {
if (dl_items(t0) == DL_INT) { int64_t got = f1(t0); t1 = dl_int(got); }
else if (t0.tag == DL_LIST && dl_items(t0) != DL_INT) { dl_value got = f2(t0); t1 = got; }
