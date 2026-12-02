# 0166. Verify dialog actions on fresh observations

Status: agreed.

Treat failed grabs as unavailable frames. Skip the foreground detector
and desktop matcher on such frames. Retry unavailable frames within the
Run opener's existing polling interval and timeout. A known desktop
still authorizes the opening chord. Run input stops on an unavailable
frame and requires fresh verification of the Run field before sending
a key. Take the final Run observation even when no Start menu fallback
was supplied.

Keep an unavailable frame, an unrecognized foreground, and an OCR
failure distinct from a recognized foreground for keyed close. Only a
fresh, recognized foreground reaches the caller's dialog-gone check.
A detector can report a positively identified desktop as ("Desktop",
None) when the close leads there. An empty caption cannot confirm that
the desktop is present. With no frame, capture_unknown returns an
empty evidence list. A captured frame remains available even when
recognition fails. A wizard with no frame keeps its UNKNOWN result.

Keep the focused-path checks before Enter. Require a caller-supplied
post-Enter check that reads the expected next state, including any
wait the guest needs. Successful typing alone cannot confirm acceptance.

Validate caption and crop coordinates before reading pixels. The normal
classic titlebar detector already excludes the bottom 40 rows. A band
that exceeds the frame yields an empty caption or no foreground. A crop
outside the frame raises ValueError before reading rows.

Host checks cover capture recovery, capture loss before input, a Run
window seen just after the timeout, failed recognition after a close
key, recognized desktop after a close, successful and rejected path
submission, and invalid bounds. The existing legacy runners, key rules
and desktop templates are unchanged. No guest reading yet.
