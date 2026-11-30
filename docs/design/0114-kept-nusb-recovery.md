# 0114 - Recovery of earlier RDC storage when Setup keeps NUSB

On Windows 98 SE, question 2037's information line and lack of a
storage choice still apply when NUSB is supported and coherent. Before
planning, Setup handles the RDC storage journal in the same way as the
other function journals, using the existing transaction recovery and
reporting any failure. A verified earlier RDC selection is kept and
reported in the console plan and Summary when USB drivers are selected.
With USB drivers out of the run, the row appears only for blocked recovery.
With /list, Setup reads the journal without recovering interrupted work
or writing to the journal. It verifies the recorded selection by hashing
and reading the installed image.
There is no new storage staging, withdrawal, or NUSB migration.

Host cases cover a verified selection, successful and failed recovery,
read-only journal handling, and absence of a fresh storage transaction.
With USB drivers out of the run, a host case checks the storage line
returned by inst_eng_fn_line. Check the console paragraph separator and
exercise the Components information line with the shipping dialog
resource and Windows font metrics in the host suite. Run the NUSB matrix
evaluator fixtures against the information line and the absence of a
storage choice.
