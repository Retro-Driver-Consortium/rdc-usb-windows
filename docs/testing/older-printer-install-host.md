# Older-systems printer install: host reading

Design record 0082, for record 0077 row 56 and tasks 19.1 and 19.7.

The host runner rebuilt and ran all 114 suites successfully, including
its x86 and amd64 legs. The Windows 95 suite reported 730 checks and
the NT installer suite 1143 checks, each with zero failures. These cover
the printer protocol ids, hosted function service, owned names, all 27
presence combinations, durable registration intent, missing and foreign
Driver ownership decisions, nine INF paths, and the retained-generation
hash budget with the complete printer set.

The focused packaging and INF fixtures passed all thirteen cases: all six
nonempty partial printer sets refused, the complete set carried, the INF
accepted, and missing monitor, missing Windows 95 monitor copy, and an NT
monitor copy each refused; an old class pin rejected leftover printer
artifacts, and release packaging refused a development commit override.
The lane's four fragments also gathered in an
isolated copy of their shared files. The full tree's fragment gathering
and list check remain blocked by duplicate question 1920 in two inherited
lane fragments. No other lane's question was changed.

The class build selected function-drivers commit
ff11b3296a373f40a273272a12ade2299b640ff1 explicitly, without changing the
class pin. It made the printer driver, monitor, stamped older INF and
import lists. The driver and monitor passed their image and import checks.
The source INF check, the source text check, and the installer arrival
comparison and arrival hash check passed. The complete installer build passed for its x86, amd64 and Win16 targets.

No guest was run for this install change. This is host evidence only;
it establishes neither warm spooler registration nor a spooler job nor
physical output. Record 0077 section 2.4 retains the outstanding readings.
