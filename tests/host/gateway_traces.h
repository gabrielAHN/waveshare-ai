#pragma once
/* Recorded from a real Hermes gateway with the gadget plugin (2026-12-28) and a stand-in model, in its three
 * busy_input_modes, with and without streaming: every frame the board's last connection got after its last question, while
 * Hermes was still busy with the questions the board had given up on. ms = after that question. turn: 0 = the frame names
 * none, -1 = the Stop command's, N = question N's. older: how many the board had given up on without seeing their end.
 * Replies are cut at 70 characters. */
typedef struct { int ms; const char *kind; int turn; const char *outcome, *text; } trace_frame;
typedef struct { const char *name; int ours, stop_ms; const char *want; const trace_frame *f; int n, older; } trace_case;
static const trace_frame trace_0[] = {   /* interrupt: the board drops, comes back and asks again */
  {0, "reply", 0, "", "Interrupting current task (iteration 1). I'll respond to your message"},
  {260, "turn.end", 4, "success", ""},
  {300, "turn.start", 5, "", ""},
  {890, "transcript", 0, "", "question 5"},
  {7820, "reply", 5, "", "Hello from the test model. You said: \"question 5\""},
  {7820, "turn.end", 5, "success", ""},
  {20940, "reply", 0, "", "Low disk space"},
};
static const trace_frame trace_1[] = {   /* interrupt: two given up, then a third */
  {10, "turn.start", 8, "", ""},
  {10, "reply", 8, "", "Interrupting current task (iteration 1). I'll respond to your message"},
  {390, "turn.end", 8, "cancelled", ""},
  {1060, "transcript", 0, "", "question 8"},
  {8500, "reply", 0, "", "Hello from the test model. You said: \"question 8\""},
  {8500, "turn.end", 8, "success", ""},
};
static const trace_frame trace_2[] = {   /* interrupt: the first answer arrives just before the second question */
  {20, "reply", 0, "", "Interrupting current task (iteration 1). I'll respond to your message"},
  {160, "turn.end", 9, "success", ""},
  {160, "turn.start", 10, "", ""},
  {770, "transcript", 0, "", "question 10"},
  {5010, "reply", 10, "", "Hello from the test model. You said: \"question 10\""},
  {5010, "turn.end", 10, "success", ""},
};
static const trace_frame trace_3[] = {   /* interrupt: asks again after a drop, then Stop at once */
  {0, "reply", 0, "", "Interrupting current task (iteration 1). I'll respond to your message"},
  {80, "reply", 0, "", "Stopped. You can continue this session."},
  {80, "turn.end", 11, "cancelled", ""},
};
static const trace_frame trace_4[] = {   /* interrupt: asks again after a drop, then Stop */
  {10, "reply", 0, "", "Interrupting current task (iteration 1). I'll respond to your message"},
  {250, "turn.end", 13, "success", ""},
  {260, "turn.start", 14, "", ""},
  {890, "transcript", 0, "", "question 14"},
  {2500, "turn.start", -1, "", ""},
  {2510, "reply", -1, "", "Stopped. You can continue this session."},
  {2510, "turn.end", -1, "success", ""},
  {2570, "turn.end", 14, "cancelled", ""},
};
static const trace_frame trace_5[] = {   /* interrupt, streaming: one question */
  {10, "turn.start", 1, "", ""},
  {660, "transcript", 0, "", "question 1"},
  {1940, "reply.delta", 1, "", "Hello"},
  {2770, "reply.delta", 1, "", "Hello from the test model. You said:"},
  {3230, "reply", 1, "", "Hello from the test model. You said: \"question 1\""},
  {3250, "turn.end", 1, "success", ""},
};
static const trace_frame trace_6[] = {   /* interrupt, streaming: the board drops, comes back and asks again */
  {10, "reply", 0, "", "Interrupting current task (iteration 1). I'll respond to your message"},
  {50, "turn.end", 4, "success", ""},
  {60, "turn.start", 5, "", ""},
  {670, "transcript", 0, "", "question 5"},
  {6890, "reply.delta", 5, "", "Hello"},
  {7710, "reply.delta", 5, "", "Hello from the test model. You said: \"question"},
  {8030, "reply", 5, "", "Hello from the test model. You said: \"question 5\""},
  {8040, "turn.end", 5, "success", ""},
};
static const trace_frame trace_7[] = {   /* interrupt, streaming: two given up, then a third */
  {0, "turn.start", 8, "", ""},
  {10, "reply", 8, "", "Interrupting current task (iteration 1). I'll respond to your message"},
  {170, "turn.end", 8, "cancelled", ""},
  {800, "transcript", 0, "", "question 8"},
  {7010, "reply.delta", 0, "", "Hello"},
  {7830, "reply.delta", 0, "", "Hello from the test model. You said:"},
  {8230, "reply", 0, "", "Hello from the test model. You said: \"question 8\""},
  {8260, "turn.end", 8, "success", ""},
};
static const trace_frame trace_8[] = {   /* interrupt, streaming: the first answer arrives just before the second question */
  {0, "reply", 0, "", "Interrupting current task (iteration 1). I'll respond to your message"},
  {10, "reply.delta", 0, "", "Hello"},
  {130, "reply", 0, "", "Hello"},
  {140, "turn.end", 9, "success", ""},
  {140, "turn.start", 10, "", ""},
  {680, "transcript", 0, "", "question 10"},
  {3870, "reply.delta", 10, "", "Hello"},
  {4700, "reply.delta", 10, "", "Hello from the test model. You said:"},
  {4920, "reply", 10, "", "Hello from the test model. You said: \"question 10\""},
  {4950, "turn.end", 10, "success", ""},
};
static const trace_frame trace_9[] = {   /* interrupt, streaming: asks again after a drop, then Stop at once */
  {10, "reply", 0, "", "Interrupting current task (iteration 1). I'll respond to your message"},
  {80, "reply", 0, "", "Stopped. You can continue this session."},
  {80, "turn.end", 11, "cancelled", ""},
};
static const trace_frame trace_10[] = {   /* interrupt, streaming: asks again after a drop, then Stop */
  {20, "reply", 0, "", "Interrupting current task (iteration 1). I'll respond to your message"},
  {240, "turn.end", 13, "success", ""},
  {250, "turn.start", 14, "", ""},
  {870, "transcript", 0, "", "question 14"},
  {2510, "turn.start", -1, "", ""},
  {2520, "reply", -1, "", "Stopped. You can continue this session."},
  {2520, "turn.end", -1, "success", ""},
  {2580, "turn.end", 14, "cancelled", ""},
};
static const trace_frame trace_11[] = {   /* queue: one question */
  {10, "turn.start", 1, "", ""},
  {670, "transcript", 0, "", "question 1"},
  {3220, "reply", 1, "", "Hello from the test model. You said: \"question 1\""},
  {3220, "turn.end", 1, "success", ""},
};
static const trace_frame trace_12[] = {   /* queue: the board drops, comes back and asks again */
  {10, "reply", 0, "", "Queued for the next turn (iteration 1). I'll respond once the current"},
  {4490, "reply", 0, "", "Hello from the test model. You said: \"question 4\""},
  {4490, "turn.end", 4, "success", ""},
  {4490, "turn.start", 5, "", ""},
  {5130, "transcript", 0, "", "question 5"},
  {12080, "reply", 5, "", "Hello from the test model. You said: \"question 5\""},
  {12080, "turn.end", 5, "success", ""},
};
static const trace_frame trace_13[] = {   /* queue: two given up, then a third */
  {3730, "reply", 0, "", "Hello from the test model. You said: \"question 6\""},
  {3730, "turn.end", 6, "success", ""},
  {3740, "turn.start", 7, "", ""},
  {4250, "transcript", 0, "", "question 7"},
  {11670, "reply", 7, "", "Hello from the test model. You said: \"question 7\""},
  {11670, "turn.end", 7, "success", ""},
  {11680, "turn.start", 8, "", ""},
  {12310, "transcript", 0, "", "question 8"},
  {19860, "reply", 8, "", "Hello from the test model. You said: \"question 8\""},
  {19860, "turn.end", 8, "success", ""},
};
static const trace_frame trace_14[] = {   /* queue: the first answer arrives just before the second question */
  {0, "reply", 0, "", "Queued for the next turn (iteration 1). I'll respond once the current"},
  {1480, "reply", 0, "", "Hello from the test model. You said: \"question 9\""},
  {1480, "turn.end", 9, "success", ""},
  {1480, "turn.start", 10, "", ""},
  {2100, "transcript", 0, "", "question 10"},
  {6480, "reply", 10, "", "Hello from the test model. You said: \"question 10\""},
  {6480, "turn.end", 10, "success", ""},
};
static const trace_frame trace_15[] = {   /* queue: asks again after a drop, then Stop at once */
  {0, "reply", 0, "", "Queued for the next turn (iteration 1). I'll respond once the current"},
  {70, "reply", 0, "", "Stopped. You can continue this session."},
  {80, "turn.end", 11, "cancelled", ""},
};
static const trace_frame trace_16[] = {   /* queue: asks again after a drop, then Stop */
  {0, "reply", 0, "", "Queued for the next turn (iteration 1). I'll respond once the current"},
  {2520, "reply", 0, "", "Stopped. You can continue this session."},
  {2520, "turn.end", 13, "cancelled", ""},
};
static const trace_frame trace_17[] = {   /* queue, streaming: one question */
  {0, "turn.start", 1, "", ""},
  {1010, "transcript", 0, "", "question 1"},
  {2480, "reply.delta", 1, "", "Hello"},
  {3320, "reply.delta", 1, "", "Hello from the test model. You"},
  {3890, "reply", 1, "", "Hello from the test model. You said: \"question 1\""},
  {3920, "turn.end", 1, "success", ""},
};
static const trace_frame trace_18[] = {   /* queue, streaming: the board drops, comes back and asks again */
  {0, "reply", 0, "", "Queued for the next turn (iteration 1). I'll respond once the current"},
  {3250, "reply.delta", 0, "", "Hello"},
  {4070, "reply.delta", 0, "", "Hello from the test model. You said:"},
  {4530, "reply", 0, "", "Hello from the test model. You said: \"question 4\""},
  {4550, "turn.end", 4, "success", ""},
  {4550, "turn.start", 5, "", ""},
  {5190, "transcript", 0, "", "question 5"},
  {11420, "reply.delta", 5, "", "Hello"},
  {12240, "reply.delta", 5, "", "Hello from the test model. You said:"},
  {12610, "reply", 5, "", "Hello from the test model. You said: \"question 5\""},
  {12620, "turn.end", 5, "success", ""},
};
static const trace_frame trace_19[] = {   /* queue, streaming: two given up, then a third */
  {2700, "reply.delta", 0, "", "Hello"},
  {3530, "reply.delta", 0, "", "Hello from the test model. You said:"},
  {3930, "reply", 0, "", "Hello from the test model. You said: \"question 6\""},
  {3940, "turn.end", 6, "success", ""},
  {3940, "turn.start", 7, "", ""},
  {4580, "transcript", 0, "", "question 7"},
  {10810, "reply.delta", 7, "", "Hello"},
  {11640, "reply.delta", 7, "", "Hello from the test model. You said:"},
  {11930, "reply", 7, "", "Hello from the test model. You said: \"question 7\""},
  {11940, "turn.end", 7, "success", ""},
  {11940, "turn.start", 8, "", ""},
  {12530, "transcript", 0, "", "question 8"},
  {18700, "reply.delta", 8, "", "Hello"},
  {19520, "reply.delta", 8, "", "Hello from the test model. You said:"},
  {19850, "reply", 8, "", "Hello from the test model. You said: \"question 8\""},
  {19860, "turn.end", 8, "success", ""},
};
static const trace_frame trace_20[] = {   /* queue, streaming: the first answer arrives just before the second question */
  {0, "reply.delta", 0, "", "Hello"},
  {0, "reply", 0, "", "Queued for the next turn (iteration 1). I'll respond once the current"},
  {810, "reply.delta", 0, "", "Hello from the test model. You"},
  {1350, "reply", 0, "", "Hello from the test model. You said: \"question 9\""},
  {1360, "turn.end", 9, "success", ""},
  {1370, "turn.start", 10, "", ""},
  {1860, "transcript", 0, "", "question 10"},
  {5070, "reply.delta", 10, "", "Hello"},
  {5890, "reply.delta", 10, "", "Hello from the test model. You"},
  {6510, "reply", 10, "", "Hello from the test model. You said: \"question 10\""},
  {6540, "turn.end", 10, "success", ""},
};
static const trace_frame trace_21[] = {   /* queue, streaming: asks again after a drop, then Stop at once */
  {10, "reply", 0, "", "Queued for the next turn (iteration 1). I'll respond once the current"},
  {80, "reply", 0, "", "Stopped. You can continue this session."},
  {80, "turn.end", 11, "cancelled", ""},
};
static const trace_frame trace_22[] = {   /* queue, streaming: asks again after a drop, then Stop */
  {10, "reply", 0, "", "Queued for the next turn (iteration 1). I'll respond once the current"},
  {2510, "reply", 0, "", "Stopped. You can continue this session."},
  {2510, "turn.end", 13, "cancelled", ""},
};
static const trace_frame trace_23[] = {   /* steer: one question */
  {10, "turn.start", 1, "", ""},
  {690, "transcript", 0, "", "question 1"},
  {3240, "reply", 1, "", "Hello from the test model. You said: \"question 1\""},
  {3240, "turn.end", 1, "success", ""},
};
static const trace_frame trace_24[] = {   /* steer: the board drops, comes back and asks again */
  {500, "transcript", 0, "", "question 5"},
  {500, "reply", 0, "", "Steered into current run (iteration 1). Your message arrives after the"},
  {4660, "reply", 0, "", "Hello from the test model. You said: \"question 4\""},
  {14340, "reply", 0, "", "Hello from the test model. You said: Gateway message origin (JSON data"},
  {14340, "turn.end", 4, "success", ""},
};
static const trace_frame trace_25[] = {   /* steer: two given up, then a third */
  {610, "transcript", 0, "", "question 8"},
  {3770, "reply", 0, "", "Hello from the test model. You said: \"question 6\""},
  {13410, "reply", 0, "", "Hello from the test model. You said: Gateway message origin (JSON data"},
  {13410, "turn.end", 6, "success", ""},
};
static const trace_frame trace_26[] = {   /* steer: the first answer arrives just before the second question */
  {600, "transcript", 0, "", "question 10"},
  {600, "reply", 0, "", "Steered into current run (iteration 1). Your message arrives after the"},
  {1110, "reply", 0, "", "Hello from the test model. You said: \"question 9\""},
  {7490, "reply", 0, "", "Hello from the test model. You said: Gateway message origin (JSON data"},
  {7490, "turn.end", 9, "success", ""},
};
static const trace_frame trace_27[] = {   /* steer: asks again after a drop, then Stop at once */
  {70, "reply", 0, "", "Stopped. You can continue this session."},
  {70, "turn.end", 11, "cancelled", ""},
  {520, "transcript", 0, "", "question 12"},
  {530, "reply", 0, "", "Steered into current run (iteration 1). Your message arrives after the"},
};
static const trace_frame trace_28[] = {   /* steer: asks again after a drop, then Stop */
  {510, "transcript", 0, "", "question 14"},
  {2540, "reply", 0, "", "Stopped. You can continue this session."},
  {2540, "turn.end", 13, "cancelled", ""},
};
static const trace_frame trace_29[] = {   /* steer, streaming: the board drops, comes back and asks again */
  {630, "transcript", 0, "", "question 5"},
  {630, "reply", 0, "", "Steered into current run (iteration 1). Your message arrives after the"},
  {1050, "reply", 0, "", "Recovered reply - the messaging platform reconnected after the origina"},
  {3250, "reply.delta", 0, "", "Hello"},
  {4080, "reply.delta", 0, "", "Hello from the test model. You said:"},
  {4500, "reply", 0, "", "Hello from the test model. You said: \"question 4\""},
  {10710, "reply.delta", 0, "", "Hello"},
  {11540, "reply.delta", 0, "", "Hello from the test model. You"},
  {12360, "reply.delta", 0, "", "Hello from the test model. You said: Gateway message origin (JSON data"},
  {13190, "reply.delta", 0, "", "Hello from the test model. You said: Gateway message origin (JSON data"},
  {14020, "reply.delta", 0, "", "Hello from the test model. You said: Gateway message origin (JSON data"},
  {14240, "reply", 0, "", "Hello from the test model. You said: Gateway message origin (JSON data"},
  {14260, "turn.end", 4, "success", ""},
};
static const trace_frame trace_30[] = {   /* steer, streaming: two given up, then a third */
  {560, "transcript", 0, "", "question 8"},
  {2650, "reply.delta", 0, "", "Hello"},
  {3470, "reply.delta", 0, "", "Hello from the test model. You said: \"question 6\""},
  {3500, "reply", 0, "", "Hello from the test model. You said: \"question 6\""},
  {9700, "reply.delta", 0, "", "Hello"},
  {10520, "reply.delta", 0, "", "Hello from the test model. You said:"},
  {11350, "reply.delta", 0, "", "Hello from the test model. You said: Gateway message origin (JSON data"},
  {12180, "reply.delta", 0, "", "Hello from the test model. You said: Gateway message origin (JSON data"},
  {13010, "reply.delta", 0, "", "Hello from the test model. You said: Gateway message origin (JSON data"},
  {13060, "reply", 0, "", "Hello from the test model. You said: Gateway message origin (JSON data"},
  {13070, "turn.end", 6, "success", ""},
};
static const trace_frame trace_31[] = {   /* steer, streaming: the first answer arrives just before the second question */
  {0, "reply.delta", 0, "", "Hello"},
  {640, "transcript", 0, "", "question 10"},
  {640, "reply", 0, "", "Steered into current run (iteration 1). Your message arrives after the"},
  {800, "reply.delta", 0, "", "Hello from the test model. You"},
  {1320, "reply", 0, "", "Hello from the test model. You said: \"question 9\""},
  {4500, "reply.delta", 0, "", "Hello"},
  {5330, "reply.delta", 0, "", "Hello from the test model. You said:"},
  {6170, "reply.delta", 0, "", "Hello from the test model. You said: Gateway message origin (JSON data"},
  {7000, "reply.delta", 0, "", "Hello from the test model. You said: Gateway message origin (JSON data"},
  {7830, "reply.delta", 0, "", "Hello from the test model. You said: Gateway message origin (JSON data"},
  {8200, "reply", 0, "", "Hello from the test model. You said: Gateway message origin (JSON data"},
  {8230, "turn.end", 9, "success", ""},
};
static const trace_frame trace_32[] = {   /* steer, streaming: asks again after a drop, then Stop at once */
  {60, "reply", 0, "", "Stopped. You can continue this session."},
  {70, "turn.end", 11, "cancelled", ""},
  {600, "transcript", 0, "", "question 12"},
  {610, "reply", 0, "", "Steered into current run (iteration 1). Your message arrives after the"},
};
static const trace_frame trace_33[] = {   /* steer, streaming: asks again after a drop, then Stop */
  {600, "transcript", 0, "", "question 14"},
  {2520, "reply", 0, "", "Stopped. You can continue this session."},
  {2520, "turn.end", 13, "cancelled", ""},
};
static const trace_case traces[] = {
  {"interrupt: the board drops, comes back and asks again", 5, 0, "\"question 5\"", trace_0, sizeof trace_0 / sizeof *trace_0, 1},
  {"interrupt: two given up, then a third", 8, 0, "\"question 8\"", trace_1, sizeof trace_1 / sizeof *trace_1, 1},
  {"interrupt: the first answer arrives just before the second question", 10, 0, "\"question 10\"", trace_2, sizeof trace_2 / sizeof *trace_2, 1},
  {"interrupt: asks again after a drop, then Stop at once", 12, 50, "", trace_3, sizeof trace_3 / sizeof *trace_3, 1},
  {"interrupt: asks again after a drop, then Stop", 14, 2500, "", trace_4, sizeof trace_4 / sizeof *trace_4, 1},
  {"interrupt, streaming: one question", 1, 0, "\"question 1\"", trace_5, sizeof trace_5 / sizeof *trace_5, 0},
  {"interrupt, streaming: the board drops, comes back and asks again", 5, 0, "\"question 5\"", trace_6, sizeof trace_6 / sizeof *trace_6, 1},
  {"interrupt, streaming: two given up, then a third", 8, 0, "\"question 8\"", trace_7, sizeof trace_7 / sizeof *trace_7, 1},
  {"interrupt, streaming: the first answer arrives just before the second question", 10, 0, "\"question 10\"", trace_8, sizeof trace_8 / sizeof *trace_8, 1},
  {"interrupt, streaming: asks again after a drop, then Stop at once", 12, 50, "", trace_9, sizeof trace_9 / sizeof *trace_9, 1},
  {"interrupt, streaming: asks again after a drop, then Stop", 14, 2510, "", trace_10, sizeof trace_10 / sizeof *trace_10, 1},
  {"queue: one question", 1, 0, "\"question 1\"", trace_11, sizeof trace_11 / sizeof *trace_11, 0},
  {"queue: the board drops, comes back and asks again", 5, 0, "\"question 5\"", trace_12, sizeof trace_12 / sizeof *trace_12, 1},
  {"queue: two given up, then a third", 8, 0, "\"question 8\"", trace_13, sizeof trace_13 / sizeof *trace_13, 2},
  {"queue: the first answer arrives just before the second question", 10, 0, "\"question 10\"", trace_14, sizeof trace_14 / sizeof *trace_14, 1},
  {"queue: asks again after a drop, then Stop at once", 12, 50, "", trace_15, sizeof trace_15 / sizeof *trace_15, 1},
  {"queue: asks again after a drop, then Stop", 14, 2500, "", trace_16, sizeof trace_16 / sizeof *trace_16, 1},
  {"queue, streaming: one question", 1, 0, "\"question 1\"", trace_17, sizeof trace_17 / sizeof *trace_17, 0},
  {"queue, streaming: the board drops, comes back and asks again", 5, 0, "\"question 5\"", trace_18, sizeof trace_18 / sizeof *trace_18, 1},
  {"queue, streaming: two given up, then a third", 8, 0, "\"question 8\"", trace_19, sizeof trace_19 / sizeof *trace_19, 2},
  {"queue, streaming: the first answer arrives just before the second question", 10, 0, "\"question 10\"", trace_20, sizeof trace_20 / sizeof *trace_20, 1},
  {"queue, streaming: asks again after a drop, then Stop at once", 12, 60, "", trace_21, sizeof trace_21 / sizeof *trace_21, 1},
  {"queue, streaming: asks again after a drop, then Stop", 14, 2500, "", trace_22, sizeof trace_22 / sizeof *trace_22, 1},
  {"steer: one question", 1, 0, "\"question 1\"", trace_23, sizeof trace_23 / sizeof *trace_23, 0},
  {"steer: the board drops, comes back and asks again", 5, 0, "Gateway message origin", trace_24, sizeof trace_24 / sizeof *trace_24, 1},
  {"steer: two given up, then a third", 8, 0, "Gateway message origin", trace_25, sizeof trace_25 / sizeof *trace_25, 2},
  {"steer: the first answer arrives just before the second question", 10, 0, "Gateway message origin", trace_26, sizeof trace_26 / sizeof *trace_26, 1},
  {"steer: asks again after a drop, then Stop at once", 12, 60, "", trace_27, sizeof trace_27 / sizeof *trace_27, 1},
  {"steer: asks again after a drop, then Stop", 14, 2500, "", trace_28, sizeof trace_28 / sizeof *trace_28, 1},
  {"steer, streaming: the board drops, comes back and asks again", 5, 0, "Gateway message origin", trace_29, sizeof trace_29 / sizeof *trace_29, 1},
  {"steer, streaming: two given up, then a third", 8, 0, "Gateway message origin", trace_30, sizeof trace_30 / sizeof *trace_30, 2},
  {"steer, streaming: the first answer arrives just before the second question", 10, 0, "Gateway message origin", trace_31, sizeof trace_31 / sizeof *trace_31, 1},
  {"steer, streaming: asks again after a drop, then Stop at once", 12, 50, "", trace_32, sizeof trace_32 / sizeof *trace_32, 1},
  {"steer, streaming: asks again after a drop, then Stop", 14, 2500, "", trace_33, sizeof trace_33 / sizeof *trace_33, 1},
};
