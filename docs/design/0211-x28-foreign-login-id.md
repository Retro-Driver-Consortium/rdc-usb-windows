# 0211 - X28 foreign Login Response ID

Status: Directed rig work for G4 item rb7.

Poke the X28.2 Login Response command ID with 0x7ABCDEF1. Each phase
starts with a fresh near guest whose retry IDs start low. Reaching the
chosen value by incrementing IDs would take more than two billion
requests.

Use the near control trace to read the actual rule operand and port 1
USB4NET Login Request IDs up to the rule fire. Use the first and last
request IDs for the current sequence, with the driver's unsigned
32-bit range comparison. Return NOT READ (RIG) if the trace cannot
establish the range or if the operand falls within it. Compare the
diagnostic with the low 24 bits of the operand. Keep the X28.2 counter,
network-up and ping requirements and the other X28 cases.

Use host selftests for the arm, the old 0x9 collision, an in-range ID
between two traced retries, missing trace evidence and a foreign ID.
