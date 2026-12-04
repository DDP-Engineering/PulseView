# TASK-5c83f5d4 - DL16 captures while a PWM output runs

stage: frame
type: fix
interaction: checkpoint
requirements:
parent:
branch: aegis/adopt-05-software
base: 559ff37dd96644054357fa13ee96e74995cf1333
opened: 2026-12-04

Edit Frame, Requirement coverage and Design directly. Write State, Log and
Rulings with `python .agentic/aegis.py` (advance, pause, log, ruling, verdict);
end each session with `advance` or `pause`.

## Done checklist (current stage)

- [ ] Frame states problem, outcome, actors, scenario, scope, examples,
      constraints, success signals, evidence and unknowns
- [ ] material claims labelled stated, observed, inferred or unknown
- [ ] decision-blocking questions answered or asked
- [ ] covering requirements named on the `requirements:` line, when they exist
- [ ] the journal's `branch:` matches the current checkout
- [ ] proposed behaviors serve the desired outcome and success signals
- [ ] scope accepted by the user (checkpoint) or recorded (autopilot)

## Frame

Problem:
Desired outcome:
Actors:
Primary scenario:
Examples:
Counterexamples:
In scope:
Out of scope:
Constraints:
Success signals:
Evidence:
Assumptions:
Unknowns:
Decision-blocking questions:
Proposed behaviors:

## Requirement coverage


## Design

Not designed yet. The frame-stage spike, removed from the source and kept here
so the work can resume on another machine (apply with `git apply`, set
`ATK_DL16_SPIKE=none|cycle|stop|restart`, build with
`build_windows_mxe.sh --offline libsigrok sigrok-cli --stage`):

```diff
diff --git a/05_Software/libsigrok/src/hardware/atk-dl16/protocol.c b/05_Software/libsigrok/src/hardware/atk-dl16/protocol.c
index 4847d02..f895f58 100644
--- a/05_Software/libsigrok/src/hardware/atk-dl16/protocol.c
+++ b/05_Software/libsigrok/src/hardware/atk-dl16/protocol.c
@@ -854,10 +854,29 @@ SR_PRIV int atk_dl16_receive_data(int fd, int revents, void *cb_data)
 	usb = sdi->conn;
 
 	switch (devc->state) {
-	case ATK_DL16_ACQ_ARM:
+	case ATK_DL16_ACQ_ARM: {
+		/* SPIKE TASK-5c83f5d4: not for commit. */
+		const char *spike = g_getenv("ATK_DL16_SPIKE");
+		int pi;
+		sr_info("SPIKE variant: %s", spike ? spike : "none");
+		if (spike && (!strcmp(spike, "stop") || !strcmp(spike, "restart"))) {
+			for (pi = 0; pi < ATK_DL16_NUM_PWM; pi++)
+				atk_dl16_pwm(sdi, pi, FALSE, 0, 0);
+			g_usleep(50000);
+		}
+		if (spike && !strcmp(spike, "cycle")) {
+			atk_dl16_set_reset(sdi, FALSE);
+			g_usleep(100000);
+		}
 		if (atk_dl16_set_reset(sdi, TRUE) != SR_OK)
 			break;
 		g_usleep(50000);
+		if (spike && !strcmp(spike, "cycle")) {
+			for (pi = 0; pi < ATK_DL16_NUM_PWM; pi++)
+				if (devc->pwm[pi].enabled)
+					atk_dl16_pwm_apply(sdi, pi);
+			g_usleep(50000);
+		}
 		/*
 		 * Drain only - do NOT send 0x15 here. The vendor's arming
 		 * sequence is wake, drain, param, trigger, and slipping a stop
@@ -870,9 +889,15 @@ SR_PRIV int atk_dl16_receive_data(int fd, int revents, void *cb_data)
 		g_usleep(50000);
 		if (atk_dl16_send_trigger(sdi) != SR_OK)
 			break;
+		if (spike && !strcmp(spike, "restart")) {
+			for (pi = 0; pi < ATK_DL16_NUM_PWM; pi++)
+				if (devc->pwm[pi].enabled)
+					atk_dl16_pwm_apply(sdi, pi);
+		}
 		devc->state = ATK_DL16_ACQ_READ;
 		devc->started_us = g_get_monotonic_time();
 		return TRUE;
+	}
 
 	case ATK_DL16_ACQ_READ:
 		got_data = FALSE;
```


## Log

- 2026-12-04 frame: journal opened
- 2026-12-04 frame: DEVIATION frame: a temporary spike in atk-dl16/protocol.c (ATK_DL16_SPIKE variants cycle, stop, restart) is built to find which arming sequence captures while PWM runs; it is reverted before build - the mechanism cannot be learned from the vendor source, whose sequence matches the driver's.
- 2026-12-04 frame: Spike results (PWM0 1 MHz 50 %, 20000 samples at 10 MHz, one sigrok-cli call): variant none armed and acquired but every channel was 0; cycle and restart armed and then hung until killed; stop got no data. Earlier, a capture after another call had left PWM0 running got no data. No capture has yet shown PWM0 on any input.

## Rulings


## State

status: blocked
reported: frame - blocked
next: On the next machine: confirm PWM0 reaches D1 with ATK-Logic (PWM0 1 MHz 50 %, capture D1 at 10 MHz), then re-apply the spike from Design and continue framing.
must_read: .agentic/tasks/TASK-5c83f5d4.md, .agentic/steps/1_frame.md
changed: spike moved from atk-dl16/protocol.c into the journal's Design section; bench_atk_dl16.sh and bench_atk_dl16_check.py drafted
evidence: sigrok-cli spike runs on the DL16; bench_atk_dl16.sh first run: scan and --show pass
issues: No capture has shown PWM0 on D1; wiring not confirmed; work moves off this machine
spec_compliance:
implementation_quality:
review_round:
