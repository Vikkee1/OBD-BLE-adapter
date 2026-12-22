/* Host-side unit tests for the OBD request state machine (main/src/obd_diag.c).
 *
 * obd_diag.c's internal functions are `static`, so instead of exposing them
 * (which would weaken the production header for no production benefit),
 * this file #includes the .c directly - a standard technique for
 * white-box-testing embedded C with internal linkage. The only two things
 * that make this buildable on a plain host gcc are: (1) the stub headers in
 * test/host/stubs/ standing in for ESP-IDF/FreeRTOS, and (2) the hooks seam
 * in obd_diag_set_hooks(), which swaps the clock/can_send/BLE-delivery
 * calls for fakes before each test.
 */

#include "test_framework.h"
#include "obd_diag.c"

/* ---------------- fakes wired through obd_diag_set_hooks() ---------------- */

static uint32_t g_clock_ms;
static uint32_t fake_now_ms(void) { return g_clock_ms; }

static struct {
    uint32_t id;
    uint8_t  payload[8];
    uint8_t  len;
    int      calls;
} g_can_tx;

static esp_err_t fake_can_send(uint32_t id, const uint8_t payload[8], const uint8_t len)
{
    g_can_tx.id  = id;
    g_can_tx.len = len;
    memcpy(g_can_tx.payload, payload, len);
    g_can_tx.calls++;
    return ESP_OK;
}

#define MAX_CAPTURED_CHUNKS 8
static struct {
    uint32_t id;
    uint8_t  data[8];
    uint16_t len;
} g_delivered[MAX_CAPTURED_CHUNKS];
static int g_delivered_count;

static bool fake_deliver(const app_msg_t *msg)
{
    if (g_delivered_count < MAX_CAPTURED_CHUNKS) {
        g_delivered[g_delivered_count].id  = msg->frame.id;
        g_delivered[g_delivered_count].len = msg->frame.dlc;
        memcpy(g_delivered[g_delivered_count].data, msg->frame.data, msg->frame.dlc);
        g_delivered_count++;
    }
    return true;
}

static void reset_fakes(void)
{
    g_clock_ms        = 0;
    g_delivered_count = 0;
    memset(&g_can_tx, 0, sizeof(g_can_tx));
}

/* Builds a transaction waiting on a response, bypassing the scheduler so
 * each test can drive obd_handle_frame()/obd_check_timeout() directly. */
static void arm_wait_resp(obd_ctx_t *c, uint8_t service, uint8_t pid, bool has_pid)
{
    memset(c, 0, sizeof(*c));
    c->mode             = STREAM;
    c->state            = REQ_WAIT_RESP;
    c->pending_service  = service;
    c->pending_pid      = pid;
    c->pending_has_pid  = has_pid;
    c->poll_gap_ms      = OBD_MIN_POLL_GAP_MS;
    c->last_tx_ms       = g_clock_ms;
    c->deadline_ms      = g_clock_ms + OBD_P2_TIMEOUT_MS;
}

static can_frame_t make_frame(uint32_t id, const uint8_t *data, uint8_t dlc)
{
    can_frame_t f = { 0 };
    f.id  = id;
    f.dlc = dlc;
    memcpy(f.data, data, dlc);
    return f;
}

/* ---------------------------------- tests ---------------------------------- */

/* The scheduler must pick whichever streamed PID is furthest past its due
 * time (README: "a slow bus degrades gracefully"). With a freshly started
 * stream, RPM (pid_table[0], staggered 0ms) is due before engine load
 * (10ms), speed (20ms), coolant (30ms) and fuel level (40ms). */
static void test_scheduler_picks_most_overdue_pid(void)
{
    obd_ctx_t c;
    memset(&c, 0, sizeof(c));
    reset_fakes();

    obd_handle_cmd(&c, START_CMD, 0);          /* mode = STREAM, due table staggered from clock=0 */

    g_clock_ms = 50;                           /* past every PID's initial due time, past poll gap */
    obd_schedule(&c);

    TEST_ASSERT_EQUAL(1, g_can_tx.calls);
    TEST_ASSERT_EQUAL(OBD_REQ_ID_FUNC, g_can_tx.id);
    TEST_ASSERT_EQUAL(0x01, g_can_tx.payload[1]);   /* service 0x01 */
    TEST_ASSERT_EQUAL(RPM_PID, g_can_tx.payload[2]);
    TEST_ASSERT_EQUAL(0, c.pid_index);              /* pid_table[0] == RPM */
    TEST_ASSERT_EQUAL(REQ_WAIT_RESP, c.state);
}

/* A matching positive response must deliver the raw service/pid/data bytes
 * upstream, close the transaction, and drop the poll gap back to the floor. */
static void test_positive_response_delivers_and_completes(void)
{
    obd_ctx_t c;
    reset_fakes();
    g_clock_ms = 1000;
    arm_wait_resp(&c, 0x01, RPM_PID, true);

    uint8_t raw[8] = { 0x04, 0x41, RPM_PID, 0x1A, 0xF8, 0, 0, 0 }; /* SF, len=4 */
    can_frame_t f = make_frame(OBD_RESP_ID_FIRST, raw, 5);

    obd_handle_frame(&c, &f);

    uint8_t expected[4] = { 0x41, RPM_PID, 0x1A, 0xF8 };
    TEST_ASSERT_EQUAL(1, g_delivered_count);
    TEST_ASSERT_EQUAL(4, g_delivered[0].len);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, g_delivered[0].data, 4);

    TEST_ASSERT_EQUAL(REQ_IDLE, c.state);
    TEST_ASSERT_EQUAL(1, c.responses);
    TEST_ASSERT_EQUAL(0, c.consecutive_failures);
    TEST_ASSERT_EQUAL(OBD_MIN_POLL_GAP_MS, c.poll_gap_ms);
    TEST_ASSERT_EQUAL(g_clock_ms + 50, c.next_due[0]);  /* rearmed at RPM's 50ms period */
}

/* NRC 0x78 (responsePending) must extend the deadline to P2* and leave the
 * transaction open - no resend, no completion. */
static void test_response_pending_extends_deadline(void)
{
    obd_ctx_t c;
    reset_fakes();
    g_clock_ms = 1000;
    arm_wait_resp(&c, 0x01, RPM_PID, true);

    uint8_t raw[8] = { 0x03, 0x7F, 0x01, 0x78, 0, 0, 0, 0 }; /* negative resp, NRC 0x78 */
    can_frame_t f = make_frame(OBD_RESP_ID_FIRST, raw, 4);

    obd_handle_frame(&c, &f);

    TEST_ASSERT_EQUAL(0, g_delivered_count);
    TEST_ASSERT_EQUAL(REQ_WAIT_RESP, c.state);
    TEST_ASSERT_EQUAL(0, c.retries);
    TEST_ASSERT_EQUAL(g_clock_ms + OBD_P2_STAR_TIMEOUT_MS, c.deadline_ms);
}

/* P2 timeout must retry up to OBD_MAX_RETRIES times, then give up: close
 * the transaction, reset the retry counter and count one more failure. */
static void test_p2_timeout_retries_then_gives_up(void)
{
    obd_ctx_t c;
    reset_fakes();
    arm_wait_resp(&c, 0x01, RPM_PID, true);
    c.pid_index = 0;

    for (int attempt = 1; attempt <= OBD_MAX_RETRIES + 1; attempt++) {
        c.state      = REQ_WAIT_RESP;           /* simulate "request was resent" */
        g_clock_ms   = c.deadline_ms + 1;        /* past P2 */
        obd_check_timeout(&c);
    }

    TEST_ASSERT_EQUAL(OBD_MAX_RETRIES + 1, c.timeouts);
    TEST_ASSERT_EQUAL(0, c.retries);             /* reset by obd_complete() on give-up */
    TEST_ASSERT_EQUAL(REQ_IDLE, c.state);
    TEST_ASSERT_EQUAL(1, c.consecutive_failures);
}

/* ISO-TP multi-frame reassembly: First Frame + two Consecutive Frames must
 * reassemble into one payload, with exactly one Flow Control frame sent
 * back (addressed to the ECU that answered, per README's known-limitations
 * note - not asserted here, just that it fires once). */
static void test_isotp_multiframe_reassembly(void)
{
    obd_ctx_t c;
    reset_fakes();
    arm_wait_resp(&c, 0x09, 0x02, true);  /* VIN request: service 0x09 pid 0x02 */

    uint8_t ff[8] = { 0x10, 20, 0x49, 0x02, 0xAA, 0xBB, 0xCC, 0xDD };
    can_frame_t f_ff = make_frame(OBD_RESP_ID_FIRST, ff, 8);
    obd_handle_frame(&c, &f_ff);

    TEST_ASSERT_EQUAL(REQ_WAIT_CF, c.state);
    TEST_ASSERT_EQUAL(1, g_can_tx.calls);
    TEST_ASSERT_EQUAL(0x30, g_can_tx.payload[0]);   /* Flow Control, ContinueToSend */

    uint8_t cf1[8] = { 0x21, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07 };
    can_frame_t f_cf1 = make_frame(OBD_RESP_ID_FIRST, cf1, 8);
    obd_handle_frame(&c, &f_cf1);
    TEST_ASSERT_EQUAL(REQ_WAIT_CF, c.state);
    TEST_ASSERT_EQUAL(0, g_delivered_count);

    uint8_t cf2[8] = { 0x22, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E };
    can_frame_t f_cf2 = make_frame(OBD_RESP_ID_FIRST, cf2, 8);
    obd_handle_frame(&c, &f_cf2);

    uint8_t expected[20] = {
        0x49, 0x02, 0xAA, 0xBB, 0xCC, 0xDD,
        0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
        0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E,
    };
    TEST_ASSERT_EQUAL(3, g_delivered_count);          /* 20 bytes chunked by 8: 8+8+4 */
    TEST_ASSERT_EQUAL(8, g_delivered[0].len);
    TEST_ASSERT_EQUAL(8, g_delivered[1].len);
    TEST_ASSERT_EQUAL(4, g_delivered[2].len);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected,      g_delivered[0].data, 8);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected + 8,  g_delivered[1].data, 8);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected + 16, g_delivered[2].data, 4);

    TEST_ASSERT_EQUAL(REQ_IDLE, c.state);
    TEST_ASSERT_EQUAL(1, c.responses);
    TEST_ASSERT_EQUAL(1, g_can_tx.calls);             /* still just the one FC frame */
}

int main(void)
{
    obd_hooks_t test_hooks = {
        .now_ms   = fake_now_ms,
        .can_send = fake_can_send,
        .deliver  = fake_deliver,
    };
    obd_diag_set_hooks(&test_hooks);

    RUN_TEST(test_scheduler_picks_most_overdue_pid);
    RUN_TEST(test_positive_response_delivers_and_completes);
    RUN_TEST(test_response_pending_extends_deadline);
    RUN_TEST(test_p2_timeout_retries_then_gives_up);
    RUN_TEST(test_isotp_multiframe_reassembly);

    return tf_summary();
}
