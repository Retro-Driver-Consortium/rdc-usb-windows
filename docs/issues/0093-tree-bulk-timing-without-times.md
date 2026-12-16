# Tree prints bulk timing counts without times

State: open. Seen in a real counters-on reading on Windows 98 SE.

RDC USB Tree's diagnostics print the bulk URB timing lines of record 0264 as
counts with "the clock's rate unknown", and no averages, because the controller
record carries the stamp counts and not the clock's rate. The registry
export of the same run holds the averages in TSC counts
(`HcdPerfLine25` to `HcdPerfLine31`), and the UAS key's clock line
(`Line41`, `hz=`) holds the rate, so the times can be computed by hand but
the report does not show them.

Fix proposed: when the rate is unknown to the controller record, take it from
the UAS counters' clock line if present, or print the raw averages with a line
saying where the rate is.
