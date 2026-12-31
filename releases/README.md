# releases

Before cutting a release, follow [the release gates checklist](../docs/build-and-test.md#the-release-gates).
Each release's section below links its install legs record: the release download installed in emulator guests before upload (archive, guest Windows version and architecture, install path and result), written by the cut as `docs/testing/release-install-<version>.md`.

A release is cut with the scope its version is bound to (from 0.1.5.0: `noboot`, with the `95\` and `nt3-4\` folders and no USB boot); the cut refuses a readme that names a folder or claims a system family that the scope strips.

USB boot, including Windows Setup media for installing onto a USB disk, the BOOT media and installed-system conversion, is planned for release 2 (roadmap question 2036). The ordinary F6 file and its two floppy images are in release 1 from 0.1.9.0 (question 2259).

0.1.2.0 drafts for the first public download
([release notes](../docs/using/release-notes-0.1.2.0.md) and
[download readme](../docs/using/readme-0.1.2.0.txt)).

From 0.1.2.0 to 0.1.8.0 each release has one download, `rdc-usb-windows-<version>.zip`
(maintainers). It carries no `EXTDRV\` and the external pin is no longer part
of a release.

From 0.1.9.0 two F6 floppy images are published beside the zip as
separate files, not inside it (maintainers; roadmap question 2259):
`rdc-usb-f6-2kxp-x86-<version>.img` and `rdc-usb-f6-2kxp-x64-<version>.img`,
each with its `.sha256` file. A release's download table lists all three
files; `releases/<version>/` holds the zip's files alone.

## Internal baseline (0.1.1.0)

The [0.1.1.0 notes](../docs/using/release-notes.md) describe the internal
baseline. [releases/0.1.1.0/](0.1.1.0/) holds the exact files from its
base package. The internal archives are `rdc-usb-windows-0.1.1.0.zip` and
`rdc-usb-windows-0.1.1.0-external.zip`.

- Release source (rdc-usb-windows) is commit `bcf186819e0f0d60af30f43652afe29c819ab432`.
- rdc-usb-core is pinned at `b8bbfc854c0ca4846b89f2031653e28890db01fa`.
- rdc-usb-function-drivers 0.1.1.0 is pinned at `ed39bc441930a9c79db48326c42ab758d42fb8ec`.
- rdc-usb-external-drivers is pinned at `18838de2e83b8f166c2e2b81d14a9bb0a074dd47`.

| Internal archive | Bytes | SHA-256 |
|---|---:|---|
| `rdc-usb-windows-0.1.1.0.zip` | 8934929 | `84515c538765964d01635c17a022ae060566377d83da9cc7a3f143eb735b606f` |
| `rdc-usb-windows-0.1.1.0-external.zip` | 212622388 | `7ed0e99b65a5226537ed4efab68f4ecd2f41abd9f45929d938a70ba7a9e973b0` |

The optional `-external` archive holds the base payload plus `EXTDRV\`,
with its own `SHA256.TXT` for the full payload. `EXTDRV\` holds drivers by
other makers, with their notices in `EXTDRV\NOTICE.md`, and is carried only
in that archive. When `EXTDRV\` is present, Setup shows the External drivers
page with its choices unticked.

The Windows x64 drivers and catalogs use the rdc-usb-windows test
certificate at `nt-x64/rdcutest.cer` (SHA-1 thumbprint
`72631CD4C2BBFE8D2B9DC2128ED4F7147C363C55`). The x64 UAS, gamepad, MIDI
and audio sets use the rdc-usb-function-drivers certificate at
`USBDRV/rdc-usb-function-drivers.cer`. On 64-bit Windows Vista to 10,
trust the applicable certificates and enable Test Mode. See
[the test-signature instructions](../docs/using/integration.md#64-bit-windows-vista-to-10-the-test-signature).

| Path | Bytes | SHA-256 |
|---|---:|---|
| `98-me/RDCUMSBT.TXT` | 392 | `67e14f7d4e7378585a5e78fcef947fefa45ce6096ed5b87ce6741e4b5442c860` |
| `98-me/cm/RDCUPFW.VXD` | 11989 | `df61d628fe2874325c23005f98f16fb54832cd8b10c9134b5a7555d106705ea7` |
| `98-me/cm/rdcucm.inf` | 17593 | `9abcb6221ebecb071e16a5edeb6d4cab21137fa1d36905c26f84a157c2ca4116` |
| `98-me/cm/rdcucm.sys` | 694443 | `4a6c8c92b107a2c53f4c7dab481c65e0f39f7910d6b04f5487dc5652fb0d0ce4` |
| `98-me/cm/tbnet/rdcunet.inf` | 5624 | `73245e4ba9f2486aad0b5a5b715974d51a44da315681c05aa49298510aa620e9` |
| `98-me/cm/tbnet/rdcunet.sys` | 20364 | `e919c080022faed45e41aa54e0df9581f6dd8c6d5c8aa4005b6c1e2404bf6240` |
| `98-me/rdcuehci.inf` | 7418 | `e7169b91ce596a0917b97d862c3bc2eb069a82c006ad31f39688a6f29fc177d0` |
| `98-me/rdcuehci.sys` | 236701 | `8aa15144f789af523e60393b17b991e74d70c71a64111c0d2a2eb1bd9b0b3565` |
| `98-me/rdcumsc.inf` | 3604 | `dabc6499b4f8f12ef4642e187ed9e38d148651fc875200b2037c1e62515391fa` |
| `98-me/rdcumsc.sys` | 171328 | `848310c18240de27f0fd9050d270fa3a30cc5a877aeab33ea271b18b701cd5ad` |
| `98-me/rdcumsio.inf` | 2004 | `5191bd9ced23cd7989c9616aa8bdc80a98ab3dbfecb7cf3280ea8c971f2e32b7` |
| `98-me/rdcumsio.pdr` | 14583 | `05a3441b1ab9ba097deb7324e63c7136c76f8bb9baa8a5291829b2b8ddc3cf7e` |
| `98-me/rdcuxhci.inf` | 49060 | `8ac918017fce34351cea57e6d9f8b868d2427ea8360bff76aa1ce89b38d0e766` |
| `98-me/rdcuxhci.sys` | 583421 | `f3c856b676dad5c5157e843b2d894409d72005e17fbb164f17bdcd6f811da785` |
| `INSTALL.BAT` | 5102 | `0314301d2d5430d4dfd65fd6c6504f497acdde45783203e5fd793414dd07822b` |
| `LICENSE` | 18431 | `189b1af95d661151e054cea10c91b3d754e4de4d3fecfb074c1fb29476f7167b` |
| `LICENSE-docs.md` | 2752 | `0d80b1bc69363ea26a544b8f0b0d46539b90ffbd50894b098358381ee59968a1` |
| `SETUP.EXE` | 81920 | `112ceba09d52aa04baff1d2d53bbcc4ec7452c74572cc65e84681617739c6527` |
| `SHA256.TXT` | 11676 | `624e03ddae52da64dd57c7b2ab4aaf5f5d1b4c67b6075799c221ef80b80cc4a1` |
| `USBDRV/audio/98-me/rdcuaud.inf` | 8742 | `6fb585ac39336bd7ddf6dade56103103566228980170a34682b23c9bb1f99bd8` |
| `USBDRV/audio/98-me/rdcuaud.sys` | 125376 | `bb3a8f977edebf9831c300f927c5f5c4d850bb9ee917d9b1e2d73c058c8fe700` |
| `USBDRV/audio/nt-x64/rdcuaud.cat` | 2377 | `9f05b273668a037af134a5843ebaaf4768370c58b143d121ffbb0e3020d5f2be` |
| `USBDRV/audio/nt-x64/rdcuaud.inf` | 8742 | `6fb585ac39336bd7ddf6dade56103103566228980170a34682b23c9bb1f99bd8` |
| `USBDRV/audio/nt-x64/rdcuaud.sys` | 168008 | `1b86a6bbef9974a65369360e13276c06a99952fe91a4c659ae3997efc8b372e4` |
| `USBDRV/audio/nt-x86/rdcuaud.inf` | 8742 | `6fb585ac39336bd7ddf6dade56103103566228980170a34682b23c9bb1f99bd8` |
| `USBDRV/audio/nt-x86/rdcuaud.sys` | 125376 | `bb3a8f977edebf9831c300f927c5f5c4d850bb9ee917d9b1e2d73c058c8fe700` |
| `USBDRV/cdc/nt-x64/rdcucdc.inf` | 8099 | `766407628bcac9b5d37cea8dcd54612565d70788df41631a9991f9504a27b232` |
| `USBDRV/cdc/nt-x86/rdcucdc.inf` | 8099 | `766407628bcac9b5d37cea8dcd54612565d70788df41631a9991f9504a27b232` |
| `USBDRV/cdc/nt-x86/rdcucdcm.inf` | 8450 | `592858efe3b256ef569f3fe45e4ed3c75c7944fd5ab34d3e99d8fe63f082eb6a` |
| `USBDRV/floppy/98-me/rdcuflp9.inf` | 1332 | `a5e46e9fec7252ead22fd32aff931235ff6a35b051670119d27d31e28c50952a` |
| `USBDRV/floppy/98-me/rdcuflpm.inf` | 1240 | `ef46785114a536677bf519181ca0782cac9288ca8bfbc51f28eead9beace7062` |
| `USBDRV/gamepad/98-me/rdcupad.sys` | 27136 | `4445dcdd031f04bac2b84cf8847ac2acb11d1025432d976a293b68be5703f424` |
| `USBDRV/gamepad/98-me/rdcupad9.inf` | 11079 | `f34d312fb5851a78a37844a37dcbf7a803449b56363b964e2a27cc5dbe6d8d07` |
| `USBDRV/gamepad/nt-x64/rdcupad.cat` | 2379 | `a96d97f2b25e944dd9ff3090142b231144c6bb3497ff7227ba09039ddfed633e` |
| `USBDRV/gamepad/nt-x64/rdcupad.sys` | 36936 | `9d9c3461ab2fa85728dd4bcf92621de03953a2cc2d3ad2c82d81d5011ed3bff7` |
| `USBDRV/gamepad/nt-x64/rdcupadx.inf` | 7889 | `ad3d0ff7de741745f95cf1c2d44965223ed9a0e725c2c89f042f62bd8ebe3fe2` |
| `USBDRV/gamepad/nt-x86/rdcupad.sys` | 27136 | `4445dcdd031f04bac2b84cf8847ac2acb11d1025432d976a293b68be5703f424` |
| `USBDRV/gamepad/nt-x86/rdcupad2.inf` | 11063 | `352df37ffe6080cf3276d9dad8fda6b137f3bffb4066ac837b8330ac18590fd3` |
| `USBDRV/gamepad/nt-x86/rdcupadx.inf` | 7889 | `ad3d0ff7de741745f95cf1c2d44965223ed9a0e725c2c89f042f62bd8ebe3fe2` |
| `USBDRV/midi/98-me/rdcumidi.inf` | 5356 | `f5439de791d490a483eb3953122cbcffceb4404bfdb22f45d802e6653c5f45f6` |
| `USBDRV/midi/98-me/rdcumidi.sys` | 48928 | `633e8ee7848b3fef50dae45e28994127a06866a5b3e5d40d771ea9927bd3f44b` |
| `USBDRV/midi/nt-x64/rdcumidi.cat` | 2381 | `0b734810d4b7dd5ae4c2bb792236d3bcac393993aa7869c54eea7a4153ba07dc` |
| `USBDRV/midi/nt-x64/rdcumidi.inf` | 5356 | `f5439de791d490a483eb3953122cbcffceb4404bfdb22f45d802e6653c5f45f6` |
| `USBDRV/midi/nt-x64/rdcumidi.sys` | 66120 | `602e66fb6d5ee87fcefdd71950bdc1826bc8d67430b64ba7a7bbb6898062d115` |
| `USBDRV/midi/nt-x86/rdcumidi.inf` | 5356 | `f5439de791d490a483eb3953122cbcffceb4404bfdb22f45d802e6653c5f45f6` |
| `USBDRV/midi/nt-x86/rdcumidi.sys` | 48928 | `633e8ee7848b3fef50dae45e28994127a06866a5b3e5d40d771ea9927bd3f44b` |
| `USBDRV/network/nt-x64/rdcurnds.inf` | 2873 | `643517075727a38011292fd47f57e46986cad569ca3cc47a4192d001928d9024` |
| `USBDRV/network/nt-x86/rdcurnds.inf` | 2873 | `643517075727a38011292fd47f57e46986cad569ca3cc47a4192d001928d9024` |
| `USBDRV/printer/98-me/rdcuprmn.dll` | 28672 | `45f2894cb3ccf85cb39475cecff1f855bb35208386ea0096bc1f3fe0022c5e52` |
| `USBDRV/printer/98-me/rdcuprn.inf` | 2655 | `fb4bc846480b5fd92285c68a3a7a97b1ab4f8afc040b0c77492d566e93c7a052` |
| `USBDRV/printer/98-me/rdcuprn.sys` | 44448 | `6e6eebfdb55115316e4eada680801a061498c1379491323336ce0b18f077f720` |
| `USBDRV/printer/98-me/rdcuprnm.inf` | 1114 | `903a7092a3a74f5984db5e3fcb8036c44f1256376220dfc4afcfef5f4edce1b2` |
| `USBDRV/ptp/98-me/rdcuptpm.inf` | 1965 | `a56b91e7119fca625293b27db66ca182bfe0183eb44230f443835b8112b5eab7` |
| `USBDRV/rdc-usb-function-drivers.cer` | 936 | `f1184b06ba9b03804bcb20a1df0a4519831e3a20f03524665face9be7fdd1904` |
| `USBDRV/serial/98-me/rdcuser.sys` | 72480 | `76b429343435d98af50eddfa4b1840885b5bf4e2ee935bf52117bdf444059466` |
| `USBDRV/serial/98-me/rdcuser9.inf` | 10877 | `730a83103bb7b9000c35fa51bd78487e6bbea85b9136849b1ab89874dee97f95` |
| `USBDRV/serial/nt-x86/rdcuser.sys` | 72480 | `76b429343435d98af50eddfa4b1840885b5bf4e2ee935bf52117bdf444059466` |
| `USBDRV/serial/nt-x86/rdcuser2.inf` | 2644 | `9e7f26f4a49601cacbd7331527115dd5da82ff469c7cf1f45edf67eedababbd5` |
| `USBDRV/storage/98-me/rdcumsc.sys` | 171328 | `848310c18240de27f0fd9050d270fa3a30cc5a877aeab33ea271b18b701cd5ad` |
| `USBDRV/storage/98-me/rdcurtsm.inf` | 2397 | `2be4be86f77625b8833511af3a1ee21fd893391e4ad92fb3c96b4c54169292ae` |
| `USBDRV/test/uac1/98-me/README.TXT` | 1330 | `7a6ee9402a5f10010a28c92a88599a5fd7bb9ec3bf2fbb9151b38134553f006c` |
| `USBDRV/test/uac1/98-me/rdcuuac1.inf` | 4085 | `b4f114df4722b7448c4de6f7ff1890b72fdf85ae27b1c912ed6f1953f97f00b0` |
| `USBDRV/test/uac1/98-me/rdcuuac1.sys` | 68928 | `acc922033ad8461e9b182f77ae04f3090ff8bc8ba1e254537a5734003f05f5b7` |
| `USBDRV/uas/98-me/rdcuas.inf` | 4655 | `56e45d6323c3128fa796517737e6067d401e181cbc737c7b90f6db78a4febd24` |
| `USBDRV/uas/98-me/rdcuas.sys` | 111136 | `69341399c1b6d8754ab51007d8c1fb58d4e86f4043d7ef6dfb1d4235a9579212` |
| `USBDRV/uas/98-me/rdcuasio.inf` | 2089 | `e4e9fed604057e1c1a26d37dfb1cb3179af29817c9160b51b6e3c9aae993c9e9` |
| `USBDRV/uas/98-me/rdcuasio.pdr` | 7037 | `5c3a7955580bc94fa6345a79e8437749fea8f7eb4dd623953df578778e4b082b` |
| `USBDRV/uas/nt-x64/rdcuas.cat` | 2373 | `8c020486673013e21ca2650f35ab602c047020ff7b783dabde10bbdc87e23800` |
| `USBDRV/uas/nt-x64/rdcuas.inf` | 4655 | `56e45d6323c3128fa796517737e6067d401e181cbc737c7b90f6db78a4febd24` |
| `USBDRV/uas/nt-x64/rdcuas.sys` | 104520 | `ae839aa7a4000dc84c0a4e10076a577f3a5fa1f79e2d9a73dbe26d12d9378b6d` |
| `USBDRV/uas/nt-x86/rdcuas.inf` | 4655 | `56e45d6323c3128fa796517737e6067d401e181cbc737c7b90f6db78a4febd24` |
| `USBDRV/uas/nt-x86/rdcuas.sys` | 111136 | `69341399c1b6d8754ab51007d8c1fb58d4e86f4043d7ef6dfb1d4235a9579212` |
| `USBDRV/video/98-me/rdcucam.exe` | 28672 | `701d23e2b92d63322fde3958f72afd0912b758319f79c2a10278cca25d2124fb` |
| `USBDRV/video/98-me/rdcuvdu.inf` | 4234 | `b8dbd4415db36d7b0db78e7dd59bc2a1ac14b6ecb302ea923925d9ae935d9ffd` |
| `USBDRV/video/98-me/rdcuvdu.sys` | 57600 | `1ce12d441c4614f29779d9bd817d42247f59bebd8c2f58a97239dab07fa7babc` |
| `USBDRV/video/nt-x86/rdcucam.exe` | 28672 | `701d23e2b92d63322fde3958f72afd0912b758319f79c2a10278cca25d2124fb` |
| `USBDRV/video/nt-x86/rdcuvdu.inf` | 4234 | `b8dbd4415db36d7b0db78e7dd59bc2a1ac14b6ecb302ea923925d9ae935d9ffd` |
| `USBDRV/video/nt-x86/rdcuvdu.sys` | 57600 | `1ce12d441c4614f29779d9bd817d42247f59bebd8c2f58a97239dab07fa7babc` |
| `nt-x64/cm/rdcucm.cat` | 2358 | `fcabfc59b778f35a2b5f90a984ae345bf2ed38cb072cbb0798236cfde3a3848e` |
| `nt-x64/cm/rdcucm.inf` | 13286 | `95d31bbc871b6bcda531012f8d8ad10c61edf562f9be087f840ad59b9f203f5f` |
| `nt-x64/cm/rdcucm.sys` | 717880 | `fa2894c9c45e367ad85281e1c60940b4cf7ee77b39a7ebb7f7a15a07e546416e` |
| `nt-x64/cm/rdcucmf.cat` | 2360 | `2986ac40cb5cd0c22a79bcd309c41c14cbfb75b5960210db2f8530d25b046579` |
| `nt-x64/cm/rdcucmf.inx` | 10499 | `4a8754f21359ac365ba9684564f705bba53c354887b317e6e5ad1520a114c49e` |
| `nt-x64/cm/tbnet/rdcunet.cat` | 2694 | `6310a534497336f0bca8eb2110087a78795185f90995a6603af11a1fcfb63ee8` |
| `nt-x64/cm/tbnet/rdcunet.inf` | 3679 | `0a5a3aa051e56e22ce867ba8eb17b88cb153ba4e51ae0e617ccebe6ccec11a4d` |
| `nt-x64/cm/tbnet/rdcunet.sys` | 23608 | `620a4e35684e6dfbb34fc9b971fad2ba95cc830479c9d6444a8b05efb10aafb4` |
| `nt-x64/cm/tbnet/rdcunet6.sys` | 25144 | `46b4b52f0f18528334fb2a87f1f32046589aa3215492e7d8cbe33c51b04c8f0c` |
| `nt-x64/rdcuflpn.inf` | 1291 | `1c06dac654c8aa73451a509e508b5e8db2fbbe88905eff8575d850059e3f3d51` |
| `nt-x64/rdcutest.cer` | 926 | `c7b3709529cb8defea354bed49969bb1df6928ad1e128662eb40e70c262b0fff` |
| `nt-x64/rdcuxhci.cat` | 2366 | `722177cc6674af622b22bfbe5c3a29d76790bd3101787c27032f5fec64951e71` |
| `nt-x64/rdcuxhci.inf` | 12607 | `6c312cc4f718656e9ef531ef60a97befb9b2df325c4f27680e9c9103bc74e325` |
| `nt-x64/rdcuxhci.sys` | 641080 | `e5a6078d7e05e44227ac30c6f2947b2e3f64afe1aaba3ba0304e45fbb1864bda` |
| `nt-x86/cm/RDCUPFW.SYS` | 13564 | `c68d44cfe70340bdb100a790fafe6c190618475a844426fb50b2373d8a17aaf7` |
| `nt-x86/cm/rdcucm.inf` | 17593 | `9abcb6221ebecb071e16a5edeb6d4cab21137fa1d36905c26f84a157c2ca4116` |
| `nt-x86/cm/rdcucm.sys` | 694443 | `4a6c8c92b107a2c53f4c7dab481c65e0f39f7910d6b04f5487dc5652fb0d0ce4` |
| `nt-x86/cm/rdcucmf.inx` | 11569 | `c08fd52c5d3c104a990d3eb5cd35b86a2b5175c3666004f6b2da1afbaa4f1938` |
| `nt-x86/cm/rdcuhlpr.sys` | 14208 | `347d14191eb13f526f9b106cbed942b209a57193a801cde8e31e5b723723a99c` |
| `nt-x86/cm/tbnet/rdcunet.inf` | 5624 | `73245e4ba9f2486aad0b5a5b715974d51a44da315681c05aa49298510aa620e9` |
| `nt-x86/cm/tbnet/rdcunet.sys` | 20364 | `e919c080022faed45e41aa54e0df9581f6dd8c6d5c8aa4005b6c1e2404bf6240` |
| `nt-x86/cm/tbnet/rdcunet6.sys` | 18944 | `452c6539b7fdb7ba478dfc32379640160ca880d9018a395aea6bc58519a2ee64` |
| `nt-x86/rdcuehci.inf` | 7418 | `e7169b91ce596a0917b97d862c3bc2eb069a82c006ad31f39688a6f29fc177d0` |
| `nt-x86/rdcuehci.sys` | 236701 | `8aa15144f789af523e60393b17b991e74d70c71a64111c0d2a2eb1bd9b0b3565` |
| `nt-x86/rdcuflpn.inf` | 1291 | `1c06dac654c8aa73451a509e508b5e8db2fbbe88905eff8575d850059e3f3d51` |
| `nt-x86/rdcuhlpr.sys` | 14208 | `347d14191eb13f526f9b106cbed942b209a57193a801cde8e31e5b723723a99c` |
| `nt-x86/rdcuxhci.inf` | 49060 | `8ac918017fce34351cea57e6d9f8b868d2427ea8360bff76aa1ce89b38d0e766` |
| `nt-x86/rdcuxhci.sys` | 583421 | `f3c856b676dad5c5157e843b2d894409d72005e17fbb164f17bdcd6f811da785` |
| `readme.txt` | 14190 | `b84c750a60d20a6b95d8addca93dc1163c2a7b89ff264a0720384a722c5759d4` |
| `tools/rdcuinst/RDCUDI.EXE` | 18416 | `994776316d0b6c25be18ae0dbb7301a327265a2c5576770349209444e11a5121` |
| `tools/rdcuinst/RDCUFIN.EXE` | 471040 | `88e4339ccf981270e07aa6f8770c2b68a0507bbe81ce11bdd393a82794ffa9bd` |
| `tools/rdcuinst/RDCUFN64.EXE` | 706048 | `15ffb0df109b6d82ce31e5d4154c098e4a6739d4239131bcf3f93de0b1e8b202` |
| `tools/rdcuinst/RDCUIN64.EXE` | 1441280 | `6092bb8a3e82e868faf4df6cb97cfbdc2fedebdb03857e780b8fdcf8e61afd5e` |
| `tools/rdcuinst/RDCUINST.EXE` | 942080 | `1295fe277b392dc4003683846ba7de4f20dedf32943c0789f1e1636161f7227d` |
| `tools/rdcuinst/RDCUSC64.EXE` | 1410048 | `d5fbfeec9e9c1543bb54b37750e799cdc55031ea14426c6dd6b1fb76c15631de` |
| `tools/rdcuinst/RDCUSCR.EXE` | 917504 | `00bca8f0a7426b10f50748bcfa987774131858e5131bb7dd8c2348974f3f309f` |
| `tools/rdcuinst/RDCUWIZ.EXE` | 1064960 | `40c7772d11f18cbe8d5535caf3c82dbc98633410986db49ea00b801585f4f215` |
| `tools/rdcuinst/RDCUWZ64.EXE` | 1605632 | `0c2de379c627d2d9c2025d3df07da010afb397a9e0abbf96743791decd0e03b3` |
| `tools/rdcuinst/README.TXT` | 47283 | `76d5c7aea75ab38263fb4b9709f447fff46e6ce26b9de9118022d3bccb872a45` |
| `tools/rdcumark/RDCUMARK.EXE` | 188416 | `c9ddf2071484f7a91b718b634be0ef044be658e20c45558c9b517837acd4ebfd` |
| `tools/rdcumark/RDCUMK64.EXE` | 217600 | `4bd797bafcd50e929270e374a672ec33f77e763ad476e440c3e1541a7be640b1` |
| `tools/rdcumark/README.TXT` | 4559 | `a214dde829fca21d7447b67b2a635dd4a92fb91aeac29f9d3f70b7886cf4bcb4` |
| `tools/rdcuqual/RDCUQUAL.EXE` | 178494 | `105dd91c00d0ef3e2877e9dd12c57363281424bd5aa2d8efd48cf949f1ded0b3` |
| `tools/rdcuqual/RDCUQUAL.TXT` | 41197 | `75cf085439f754989f1b4191630e7b1346f7212a736253046e02d3aa322bc71f` |
| `tools/rdcutree/RDCUTR32.EXE` | 774144 | `1c45a196c0b23a9f8b75af7fcd3018bac5d5e8451518a8b36bda94846e25f5b9` |
| `tools/rdcutree/RDCUTR64.EXE` | 1043456 | `a7cf24c1ba4d692712b5773d0d522c6bf13914e25b2dceef067d2e6f347028a1` |
| `tools/rdcutree/README.TXT` | 37314 | `1abdcf9202df7e21f0934b3e955f2679b9abebc891f595b849bb464daf74658b` |

## Release 0.1.2.0

[releases/0.1.2.0/](0.1.2.0/) holds the exact files from the base download.

- Release source (rdc-usb-windows) is commit `b51263e36d869894091e966ee8678809f2c19a2e`.
- Release scope is `98-up`.
- rdc-usb-core (xHCI) is pinned at `b67d9ff9910302b4e921f590fb46cbee66e1b5b2`.
- rdc-usb-core (EHCI) is pinned at `b67d9ff9910302b4e921f590fb46cbee66e1b5b2`.
- rdc-usb-function-drivers is pinned at `e67b169ccec925d531c977d08ae4d8a52aa50585`.

GATES WAIVED.

Gates waived by the maintainers: 0.1.2.0 released before its guest gates (maintainers, 12-02): the gate legs run on the signed release after the cut; findings go to 0.1.3.0.

Windows x64 signing certificate thumbprint `72631CD4C2BBFE8D2B9DC2128ED4F7147C363C55`.

| Download | Bytes | SHA-256 |
|---|---:|---|
| `rdc-usb-windows-0.1.2.0.zip` | 9055367 | `4f8f743e3239830c3611eaf1882ecd98c0cb5e5b00be6a3c2a50482546152ae8` |

Compared with snapshot 0.1.1.0: 26 unchanged, 0 added, 0 removed, 98 changed.

| Path | Bytes | SHA-256 |
|---|---:|---|
| `98-me/RDCUMSBT.TXT` | 392 | `f12f79843607178c433d730a2efc28140941b1fb1ffc444f24f9f2f3c61cccf1` |
| `98-me/cm/RDCUPFW.VXD` | 12353 | `66023d0eccddb718c758b1455e79ef5a73cc0fdb784eda997014e59cb43b6c89` |
| `98-me/cm/rdcucm.inf` | 17593 | `572780a8a7d2acf8d9d7ae02c9a995dfb4e69b3271c7dd6d442287da34c2ff28` |
| `98-me/cm/rdcucm.sys` | 696667 | `c82cbcacfbb3d32228f9058fdd33cbd114577b50c70bb981a931b15bc3938b90` |
| `98-me/cm/tbnet/rdcunet.inf` | 5624 | `4bf3448c2e418219a4429f427c30b89270b0739cd2daee893a7b5e9fbfe0894b` |
| `98-me/cm/tbnet/rdcunet.sys` | 20364 | `d488110fa0a7acb8adfd6fa15d846d60553829c1d1a69b3f12e4f8ad19849ec1` |
| `98-me/rdcuehci.inf` | 7418 | `7a511f537e952b302247497077d597475a3cbe662c601a58769542f4243126e2` |
| `98-me/rdcuehci.sys` | 238765 | `8478d773c77054cc8f8ab02da16c63692bf09c9dbb23135e88be00f890f41661` |
| `98-me/rdcumsc.inf` | 3604 | `ac87f1a17d8fda0e682c779c091dec065572b4b502ff23a28eeb34409b387e42` |
| `98-me/rdcumsc.sys` | 210336 | `5c145c58252d024f2ae396b9974fac831f101ce54156f6ba22f8f7da380f777b` |
| `98-me/rdcumsio.inf` | 2004 | `d3dde15657df7a79fb398f79f7cdeecd631bc5cc89892cd21068bdb6614ef52c` |
| `98-me/rdcumsio.pdr` | 15251 | `ae7e1180a8e8d37b15727259b1349b886a1be7db5731766a7aee15e6e5ec5582` |
| `98-me/rdcuxhci.inf` | 48985 | `fb5777249ec8166981cbcb6c0d8fb2c55ef6f926d5386394cbdf136a9f74b73e` |
| `98-me/rdcuxhci.sys` | 593949 | `98041a05daa7b8fb4d04290effae50f1c1e0bea909df48945a341790967918b4` |
| `INSTALL.BAT` | 5104 | `23a5e001f2d96ac02bc7af64c9afb7833d27b8591f1baa026f6d2b1a59ff901e` |
| `LICENSE` | 18431 | `189b1af95d661151e054cea10c91b3d754e4de4d3fecfb074c1fb29476f7167b` |
| `LICENSE-docs.md` | 2752 | `0d80b1bc69363ea26a544b8f0b0d46539b90ffbd50894b098358381ee59968a1` |
| `SETUP.EXE` | 81920 | `04f83ffeae53fca42a9ed10f6cf4d1cd2a7d3da544b99b5229d94872c0ed64c7` |
| `SHA256.TXT` | 11676 | `893f62b256d2c79c19b99d241b601eeea448b37c3ff27ff43b5cff1c4cf1bab0` |
| `USBDRV/audio/98-me/rdcuaud.inf` | 8742 | `9675833b4024a71a80f59a957f6b8f85f6a0697b922a9d01e15248068f8e06b5` |
| `USBDRV/audio/98-me/rdcuaud.sys` | 125952 | `cd1d58f63b644ba099596feb5fdb2db53edfe5034b9779ee4bf2a1cb9d63496f` |
| `USBDRV/audio/nt-x64/rdcuaud.cat` | 2377 | `44099fc2339918e79fca714ebd118515dbd790037ae88b4873a186900106f6fa` |
| `USBDRV/audio/nt-x64/rdcuaud.inf` | 8742 | `9675833b4024a71a80f59a957f6b8f85f6a0697b922a9d01e15248068f8e06b5` |
| `USBDRV/audio/nt-x64/rdcuaud.sys` | 169032 | `2a49b045b46075abaaf394a3bd640ed3dab924b7cde73a85996014e60cd68c13` |
| `USBDRV/audio/nt-x86/rdcuaud.inf` | 8742 | `9675833b4024a71a80f59a957f6b8f85f6a0697b922a9d01e15248068f8e06b5` |
| `USBDRV/audio/nt-x86/rdcuaud.sys` | 125952 | `cd1d58f63b644ba099596feb5fdb2db53edfe5034b9779ee4bf2a1cb9d63496f` |
| `USBDRV/cdc/nt-x64/rdcucdc.inf` | 8099 | `766407628bcac9b5d37cea8dcd54612565d70788df41631a9991f9504a27b232` |
| `USBDRV/cdc/nt-x86/rdcucdc.inf` | 8099 | `766407628bcac9b5d37cea8dcd54612565d70788df41631a9991f9504a27b232` |
| `USBDRV/cdc/nt-x86/rdcucdcm.inf` | 8450 | `592858efe3b256ef569f3fe45e4ed3c75c7944fd5ab34d3e99d8fe63f082eb6a` |
| `USBDRV/floppy/98-me/rdcuflp9.inf` | 1332 | `a5e46e9fec7252ead22fd32aff931235ff6a35b051670119d27d31e28c50952a` |
| `USBDRV/floppy/98-me/rdcuflpm.inf` | 1240 | `ef46785114a536677bf519181ca0782cac9288ca8bfbc51f28eead9beace7062` |
| `USBDRV/gamepad/98-me/rdcupad.sys` | 27136 | `4445dcdd031f04bac2b84cf8847ac2acb11d1025432d976a293b68be5703f424` |
| `USBDRV/gamepad/98-me/rdcupad9.inf` | 11079 | `f34d312fb5851a78a37844a37dcbf7a803449b56363b964e2a27cc5dbe6d8d07` |
| `USBDRV/gamepad/nt-x64/rdcupad.cat` | 2379 | `8df865b7b0890e18ea43440578b523924b9de6ffa64e8b68046d3cb93006c9f3` |
| `USBDRV/gamepad/nt-x64/rdcupad.sys` | 36936 | `085a6a430070e197d46582219a9797e0e8455b11a1dd5c6449f6b8283f2d3b0a` |
| `USBDRV/gamepad/nt-x64/rdcupadx.inf` | 7889 | `0e0c6e6b092d0133a5e620771bb6f9d7494b5686141048f622ed44bf4b784020` |
| `USBDRV/gamepad/nt-x86/rdcupad.sys` | 27136 | `4445dcdd031f04bac2b84cf8847ac2acb11d1025432d976a293b68be5703f424` |
| `USBDRV/gamepad/nt-x86/rdcupad2.inf` | 11063 | `352df37ffe6080cf3276d9dad8fda6b137f3bffb4066ac837b8330ac18590fd3` |
| `USBDRV/gamepad/nt-x86/rdcupadx.inf` | 7889 | `ad3d0ff7de741745f95cf1c2d44965223ed9a0e725c2c89f042f62bd8ebe3fe2` |
| `USBDRV/midi/98-me/rdcumidi.inf` | 5356 | `f84949a5b1a37855553ef6c805b29253486aaa6e928e71eb7a397ad197ace3bf` |
| `USBDRV/midi/98-me/rdcumidi.sys` | 49536 | `0eced963736336c7dd97a6332d12681bd21653d8100d5c93fe789c76a41c6d6d` |
| `USBDRV/midi/nt-x64/rdcumidi.cat` | 2381 | `34a1dfebe461f3e0577b0b0c3590993649553a5f17d06bd7205679a827b61f68` |
| `USBDRV/midi/nt-x64/rdcumidi.inf` | 5356 | `f84949a5b1a37855553ef6c805b29253486aaa6e928e71eb7a397ad197ace3bf` |
| `USBDRV/midi/nt-x64/rdcumidi.sys` | 66632 | `9648d21395bb4b7e2bae80b94c2f969acd628c04a80182ccdaf0f1e61888e4df` |
| `USBDRV/midi/nt-x86/rdcumidi.inf` | 5356 | `f84949a5b1a37855553ef6c805b29253486aaa6e928e71eb7a397ad197ace3bf` |
| `USBDRV/midi/nt-x86/rdcumidi.sys` | 49536 | `0eced963736336c7dd97a6332d12681bd21653d8100d5c93fe789c76a41c6d6d` |
| `USBDRV/network/nt-x64/rdcurnds.inf` | 2873 | `643517075727a38011292fd47f57e46986cad569ca3cc47a4192d001928d9024` |
| `USBDRV/network/nt-x86/rdcurnds.inf` | 2873 | `643517075727a38011292fd47f57e46986cad569ca3cc47a4192d001928d9024` |
| `USBDRV/printer/98-me/rdcuprmn.dll` | 28672 | `a3f5c374167b2ef87cde0a88197c6cb93954a675ed139c66f2dcb80660ddca95` |
| `USBDRV/printer/98-me/rdcuprn.inf` | 2655 | `0079faa310cde1b6f33c6cc9b4f8c20209a1ed95f37c7db473a1db6ae4622db7` |
| `USBDRV/printer/98-me/rdcuprn.sys` | 45056 | `2c7f6f65d40bb77d4d04493da6ceda84d031a0883d8e4c105f259e1b59ac2b06` |
| `USBDRV/printer/98-me/rdcuprnm.inf` | 1114 | `ed144be31d37f2db8558bd68911e70fdf0b381935e91da756ec6c9eea28ea762` |
| `USBDRV/ptp/98-me/rdcuptpm.inf` | 1965 | `a56b91e7119fca625293b27db66ca182bfe0183eb44230f443835b8112b5eab7` |
| `USBDRV/rdc-usb-function-drivers.cer` | 936 | `f1184b06ba9b03804bcb20a1df0a4519831e3a20f03524665face9be7fdd1904` |
| `USBDRV/serial/98-me/rdcuser.sys` | 73088 | `265d533cf69a7821bf4cf3fd8ca867f2d4d608fbc5788c9834707a4f673b92c0` |
| `USBDRV/serial/98-me/rdcuser9.inf` | 10877 | `ae3cb9a9ae7835eba8b5e3e89474d2b8be52b9e10f7466b18507568842984b3f` |
| `USBDRV/serial/nt-x86/rdcuser.sys` | 73088 | `265d533cf69a7821bf4cf3fd8ca867f2d4d608fbc5788c9834707a4f673b92c0` |
| `USBDRV/serial/nt-x86/rdcuser2.inf` | 2644 | `1e4fd01c4b8dd855c92e4465bca46b3b8df53b8fb718de88c4dc198b03fd0d0e` |
| `USBDRV/storage/98-me/rdcumsc.sys` | 210336 | `5c145c58252d024f2ae396b9974fac831f101ce54156f6ba22f8f7da380f777b` |
| `USBDRV/storage/98-me/rdcurtsm.inf` | 2397 | `797a192473bf535d22ec85c300ec0923f60597b5613df339ec14123c5741b23e` |
| `USBDRV/test/uac1/98-me/README.TXT` | 1330 | `7a6ee9402a5f10010a28c92a88599a5fd7bb9ec3bf2fbb9151b38134553f006c` |
| `USBDRV/test/uac1/98-me/rdcuuac1.inf` | 4085 | `b4f114df4722b7448c4de6f7ff1890b72fdf85ae27b1c912ed6f1953f97f00b0` |
| `USBDRV/test/uac1/98-me/rdcuuac1.sys` | 68928 | `acc922033ad8461e9b182f77ae04f3090ff8bc8ba1e254537a5734003f05f5b7` |
| `USBDRV/uas/98-me/rdcuas.inf` | 4981 | `1896e47956ae8b053b6fb35c921a878a61e141627da5dd500e399fc54c6cece2` |
| `USBDRV/uas/98-me/rdcuas.sys` | 154368 | `ab9e4c7c969a5a2d1441f29e2008f0915442aa7c26d82f6d215dcf14aae50304` |
| `USBDRV/uas/98-me/rdcuasio.inf` | 2089 | `d442d32ce4368d653e7250043eea5062bbe22c79d0e773a8912968fd99fd4aa6` |
| `USBDRV/uas/98-me/rdcuasio.pdr` | 7849 | `59114a351f6b45ded2da4b5bb629258cc725a2fb3968aa4f8e68e8262fbdfcd3` |
| `USBDRV/uas/nt-x64/rdcuas.cat` | 2373 | `1e9e536ad0e602de7f314a25e21b2cfdfc038b58293108a7f5a7010ee3c9b815` |
| `USBDRV/uas/nt-x64/rdcuas.inf` | 4981 | `1896e47956ae8b053b6fb35c921a878a61e141627da5dd500e399fc54c6cece2` |
| `USBDRV/uas/nt-x64/rdcuas.sys` | 136776 | `47dbff89a24f3149860c7d3c13a3bb9ab3c1f9f35893a82eec7713bb5b4167d7` |
| `USBDRV/uas/nt-x86/rdcuas.inf` | 4981 | `1896e47956ae8b053b6fb35c921a878a61e141627da5dd500e399fc54c6cece2` |
| `USBDRV/uas/nt-x86/rdcuas.sys` | 154368 | `ab9e4c7c969a5a2d1441f29e2008f0915442aa7c26d82f6d215dcf14aae50304` |
| `USBDRV/video/98-me/rdcucam.exe` | 28672 | `701d23e2b92d63322fde3958f72afd0912b758319f79c2a10278cca25d2124fb` |
| `USBDRV/video/98-me/rdcuvdu.inf` | 4446 | `a705a63b09b109f3c1d4626d426d3bedb724ae4feb94988f40cce6d4cdb1dde2` |
| `USBDRV/video/98-me/rdcuvdu.sys` | 58208 | `0cca13923d45750299bba5c587e39d8e97052e75ad3323910ff62ac3c28eba20` |
| `USBDRV/video/nt-x86/rdcucam.exe` | 28672 | `701d23e2b92d63322fde3958f72afd0912b758319f79c2a10278cca25d2124fb` |
| `USBDRV/video/nt-x86/rdcuvdu.inf` | 4446 | `a705a63b09b109f3c1d4626d426d3bedb724ae4feb94988f40cce6d4cdb1dde2` |
| `USBDRV/video/nt-x86/rdcuvdu.sys` | 58208 | `0cca13923d45750299bba5c587e39d8e97052e75ad3323910ff62ac3c28eba20` |
| `nt-x64/cm/rdcucm.cat` | 2358 | `159d09e1e2a1ff396888a234bbec675a8580886e4b412d2226649d64b28e3458` |
| `nt-x64/cm/rdcucm.inf` | 13286 | `c4242fc73ffd69e4093f968397980924fb76327c3df2c96c868865f078e6b8c8` |
| `nt-x64/cm/rdcucm.sys` | 721464 | `13c48f5268891f299673e45defa24caa419f4e366178eebbca65332a9e61cd2c` |
| `nt-x64/cm/rdcucmf.cat` | 2360 | `ec8a899ae22c5057fbfb09eca0ad384131de82788b1ccf1deaa2f952d02caaae` |
| `nt-x64/cm/rdcucmf.inx` | 10499 | `4fd9cfd71bc6d6e72ee3a82aa298a7c0640444959fe23e88b3d4f50eb25f9b24` |
| `nt-x64/cm/tbnet/rdcunet.cat` | 2694 | `acaa0d17138a19941f4b73475eee9e5ba92a7b45ecfd5e5cc3f1af01e0f7d56d` |
| `nt-x64/cm/tbnet/rdcunet.inf` | 3679 | `40f69f71241476484daf1afd2c63c74bff637f7bc9a934298fbebdc6e8d55776` |
| `nt-x64/cm/tbnet/rdcunet.sys` | 23608 | `94950f9359fa533dc9ba35f315122d6dae11a9c3f3530101f5421bc4fd5fb7a8` |
| `nt-x64/cm/tbnet/rdcunet6.sys` | 25144 | `bd192a511925897383125deaeb77f09495905891b01b99832a6dc317a8deadba` |
| `nt-x64/rdcuflpn.inf` | 1291 | `1c06dac654c8aa73451a509e508b5e8db2fbbe88905eff8575d850059e3f3d51` |
| `nt-x64/rdcutest.cer` | 926 | `c7b3709529cb8defea354bed49969bb1df6928ad1e128662eb40e70c262b0fff` |
| `nt-x64/rdcuxhci.cat` | 2366 | `737c54af1d72bd27074a9b53b7ff1531e57d5aa30d2fc661329557f955a78024` |
| `nt-x64/rdcuxhci.inf` | 12326 | `05196b89f6e4a5b811ac94fec099deb3cabb57414b0c4291c6e5f55a8729e303` |
| `nt-x64/rdcuxhci.sys` | 657464 | `a8ccc10b049a89654afa2d136d63b3659f99b05a59b35099c6cf8decabfec85c` |
| `nt-x86/cm/RDCUPFW.SYS` | 13564 | `795e5eaa41ff24880912953320f513ecbe2040dc2eff160cb35cf42a5b4567e2` |
| `nt-x86/cm/rdcucm.inf` | 17593 | `572780a8a7d2acf8d9d7ae02c9a995dfb4e69b3271c7dd6d442287da34c2ff28` |
| `nt-x86/cm/rdcucm.sys` | 696667 | `c82cbcacfbb3d32228f9058fdd33cbd114577b50c70bb981a931b15bc3938b90` |
| `nt-x86/cm/rdcucmf.inx` | 11569 | `bb3e575c638ceb6f7f7f6bdbbed053372892ffca89bf6dd71afdab5f78dfb976` |
| `nt-x86/cm/rdcuhlpr.sys` | 14208 | `614c50812b50daed21c5ea56dcb8f71682d49c1bcced246a750276ccfb4b8d35` |
| `nt-x86/cm/tbnet/rdcunet.inf` | 5624 | `4bf3448c2e418219a4429f427c30b89270b0739cd2daee893a7b5e9fbfe0894b` |
| `nt-x86/cm/tbnet/rdcunet.sys` | 20364 | `d488110fa0a7acb8adfd6fa15d846d60553829c1d1a69b3f12e4f8ad19849ec1` |
| `nt-x86/cm/tbnet/rdcunet6.sys` | 18944 | `9bac2f5f8350b1ada898f6844cba27d043bab99fdc3bcc3bb598240c9efd1990` |
| `nt-x86/rdcuehci.inf` | 7418 | `7a511f537e952b302247497077d597475a3cbe662c601a58769542f4243126e2` |
| `nt-x86/rdcuehci.sys` | 238765 | `8478d773c77054cc8f8ab02da16c63692bf09c9dbb23135e88be00f890f41661` |
| `nt-x86/rdcuflpn.inf` | 1291 | `1c06dac654c8aa73451a509e508b5e8db2fbbe88905eff8575d850059e3f3d51` |
| `nt-x86/rdcuhlpr.sys` | 14208 | `614c50812b50daed21c5ea56dcb8f71682d49c1bcced246a750276ccfb4b8d35` |
| `nt-x86/rdcuxhci.inf` | 48985 | `fb5777249ec8166981cbcb6c0d8fb2c55ef6f926d5386394cbdf136a9f74b73e` |
| `nt-x86/rdcuxhci.sys` | 593949 | `98041a05daa7b8fb4d04290effae50f1c1e0bea909df48945a341790967918b4` |
| `readme.txt` | 15268 | `251eaa313dc7e7aed88f8cb88d420a42235780362fc89e3e1d7a1b4866a34c78` |
| `tools/rdcuinst/RDCUDI.EXE` | 18992 | `46cbdffda27d5012416e18a406e20408209b351eef379cf65d85c3b172767b8c` |
| `tools/rdcuinst/RDCUFIN.EXE` | 487424 | `15596968e965d3d4677c712bb9d67c988598567eaf065a34d9d83b8bfac0dc9e` |
| `tools/rdcuinst/RDCUFN64.EXE` | 727552 | `074a886219ba121e40aa79bc5b78a9572f384fd6025a6982c26bae551243d233` |
| `tools/rdcuinst/RDCUIN64.EXE` | 1431040 | `9fb108f0064d61968cc3e1f456346420fff2d0412550e2147631278578666fa1` |
| `tools/rdcuinst/RDCUINST.EXE` | 933888 | `8cd0e636e73c72aee58a805c2f1076269b512e94855ed174362e3da61b90fd70` |
| `tools/rdcuinst/RDCUSC64.EXE` | 1400320 | `d47f0f72998de29a046a0f2ccfdf3c153bb732364c2313010870fbc63696acda` |
| `tools/rdcuinst/RDCUSCR.EXE` | 909312 | `6058716c991ba06234af88b9fecc8e1ae0cd6c8a6454a34e6c8fdd70c6d8deab` |
| `tools/rdcuinst/RDCUWIZ.EXE` | 1040384 | `47f3f8709adc07b8a8db34187f0d7f6ce57bc67e91f862dda08e67769ff667e2` |
| `tools/rdcuinst/RDCUWZ64.EXE` | 1566208 | `652cef499483d38438007b0fe7c9fce9970ec2503f0337a549909154a437f091` |
| `tools/rdcuinst/README.TXT` | 46484 | `36621611328f0f9e37c62ac447951a1626ff41e00776df425d416b3f650a86a3` |
| `tools/rdcumark/RDCUMARK.EXE` | 184320 | `931eef3ce7302c9a4111b7d8758fcf2e47b495d64172864cf9c0a0b629735516` |
| `tools/rdcumark/RDCUMK64.EXE` | 211968 | `a50da6c8d2c597dc45c5c62db04b0057f9960f7e1ac6a41f63d2136d457213d7` |
| `tools/rdcumark/README.TXT` | 4609 | `88af6632957108941890b8e4fb89ed287a105f9d45aae0fc85e85c63bcb7ddc9` |
| `tools/rdcuqual/RDCUQUAL.EXE` | 178494 | `3aa0c97b892d871480a6e05b1d61a905d2904c363ebc2da1aac3fe4537b3d111` |
| `tools/rdcuqual/RDCUQUAL.TXT` | 41197 | `75cf085439f754989f1b4191630e7b1346f7212a736253046e02d3aa322bc71f` |
| `tools/rdcutree/RDCUTR32.EXE` | 770048 | `7decb9624468681885fb353a4defa58fafd898a9c1bba06e265541b61a1332cf` |
| `tools/rdcutree/RDCUTR64.EXE` | 1040384 | `d001ba223a12ebeb9b82c4b1d3cab4f247bfca67dc73c3c4adafdf57bca93878` |
| `tools/rdcutree/README.TXT` | 37314 | `1abdcf9202df7e21f0934b3e955f2679b9abebc891f595b849bb464daf74658b` |

## Release 0.1.3.0

[releases/0.1.3.0/](0.1.3.0/) holds the exact files from the base download.

- Release source (rdc-usb-windows) is commit `7a2f6f91148d8ee69add850a1cff140db8c2242a`.
- Release scope is `98-up`.
- rdc-usb-core (xHCI) is pinned at `09ae30323f6123091dc0de6df13a09d8e8c4e032`.
- rdc-usb-core (EHCI) is pinned at `b67d9ff9910302b4e921f590fb46cbee66e1b5b2`.
- rdc-usb-function-drivers is pinned at `3a774878c68afc37506168acfb3efcd20e6323d8`.

GATES ACCEPTED WITH EXCEPTIONS.

The stress, upgrade and install gates ran on the signed download (SHA-256 `819626b9bc52cc23d29c76fc2a9e19ef1c53068de3f91bbfaa627843b748c5de`). Every product check passed. Three required runs were not read, for rig or Windows reasons, and the maintainers accepted them as the gate's exceptions: upgrade x98-me-late (Windows Me's power-off stall, issue 0074, which also occurs with the 0.1.2.0 drivers and on systems without them); upgrade x98-xp-single-nologon (the XP base logs on at the idle boot, so the no-logon case cannot be staged on it); and install me on the final download (the same power-off stall after the planned unplug; the nearest reading, the same leg on an earlier cut of this release, passed every device check, and the later product changes do not touch the Me install path).

Windows x64 signing certificate thumbprint `72631CD4C2BBFE8D2B9DC2128ED4F7147C363C55`.

| Download | Bytes | SHA-256 |
|---|---:|---|
| `rdc-usb-windows-0.1.3.0.zip` | 9315618 | `819626b9bc52cc23d29c76fc2a9e19ef1c53068de3f91bbfaa627843b748c5de` |

Compared with snapshot 0.1.2.0: 8 unchanged, 2 added, 0 removed, 116 changed.

| Path | Bytes | SHA-256 |
|---|---:|---|
| `98-me/RDCUMSBT.TXT` | 392 | `e75551223b1787814dbdf6199ab802e625e5869304aff59639fbba62099d6caa` |
| `98-me/cm/RDCUPFW.VXD` | 12353 | `10b6dc9704970f29b8c1ad2122581afb1cb87d344d124dcd33af1ad3bdc3e4eb` |
| `98-me/cm/rdcucm.inf` | 17593 | `2071143b675290902acf8d6e6b80fefb66589060d9f782c3a8be838d64c3b337` |
| `98-me/cm/rdcucm.sys` | 697035 | `62f3da0376f76d7ddca9ba8a250da7f0354cf8d43011d46119db0f4c3a427964` |
| `98-me/cm/tbnet/rdcunet.inf` | 5624 | `03ca04762c2cc4ef85646637fb28270eab8418f74a3eec5d4e03e6d4c181d96c` |
| `98-me/cm/tbnet/rdcunet.sys` | 20364 | `8f9f973460c1644d828463cc7f886878e4dbaa652243cf458876f0748c664d99` |
| `98-me/fe/rdcuxhci.inf` | 48730 | `28a92282029882b1ac1cbfaa1775bd3f1b761e7bb126589210b3fca4d0f17d27` |
| `98-me/rdcuehci.inf` | 7418 | `4fe8a8a4f8ee6d5b8157f770ff742c6370b764a4ad8eae5fdaa3f9fab5c6f1e3` |
| `98-me/rdcuehci.sys` | 238765 | `0f3401546e18140d1f2c51d4f3d7d4bc2d391b8447b9fd31c9034ba752e2cfd5` |
| `98-me/rdcumsc.inf` | 3604 | `1cd9400cbf868f33f0e94654e3ba7958f6dfa241abba40c22f0b9511d798f056` |
| `98-me/rdcumsc.sys` | 215776 | `54b12c4fa43fed1150c6f0eeee28599f0843ee682955175001b36a43a6e96eb7` |
| `98-me/rdcumsio.inf` | 2004 | `933e2138396952e7c61726321b5f548a5f94a57fa37f52bc53400aed4b4f3c3e` |
| `98-me/rdcumsio.pdr` | 15251 | `ede75259853cb764adddd856e2812083f8dd06eb1b7d8dbecacf877b1aa11721` |
| `98-me/rdcuxhci.inf` | 49215 | `695a138836e17f07fd3c59f11d8c361f6f8b1c50be8b95156704ffd39a1cea3b` |
| `98-me/rdcuxhci.sys` | 599181 | `d7f0e33e845fe9acedf749bec48a591a5e692a6a3556ebc780907f3d9d951259` |
| `INSTALL.BAT` | 5104 | `23a5e001f2d96ac02bc7af64c9afb7833d27b8591f1baa026f6d2b1a59ff901e` |
| `LICENSE` | 18431 | `189b1af95d661151e054cea10c91b3d754e4de4d3fecfb074c1fb29476f7167b` |
| `LICENSE-docs.md` | 2752 | `0d80b1bc69363ea26a544b8f0b0d46539b90ffbd50894b098358381ee59968a1` |
| `SETUP.EXE` | 81920 | `0a5950d3774b1626371fc6a7f2ffca9a187f9947895f1732b0f34de81da24015` |
| `SHA256.TXT` | 11846 | `963892c6994ca3d9426c52c822e2a28be90eef3a7f87242b92a660c3393a8761` |
| `USBDRV/audio/98-me/rdcuaud.inf` | 11763 | `6d057baf40521d7c2e3c5a25f21c98e9965e0c4c851c0571614e14a815dab9fb` |
| `USBDRV/audio/98-me/rdcuaud.sys` | 130528 | `e058648807081cac397b5392e733617513d09e0d3f3504589467b3628a72e42e` |
| `USBDRV/audio/nt-x64/rdcuaud.cat` | 2377 | `ad5ae928059760df6f73f1a4a2213e198b755003dcad75805185758555d61a74` |
| `USBDRV/audio/nt-x64/rdcuaud.inf` | 11763 | `6d057baf40521d7c2e3c5a25f21c98e9965e0c4c851c0571614e14a815dab9fb` |
| `USBDRV/audio/nt-x64/rdcuaud.sys` | 168520 | `cb44027aeda528bcc49b44b4bace86586cfbe49ca926c9e5de60f5502e13c313` |
| `USBDRV/audio/nt-x86/rdcuaud.inf` | 11763 | `6d057baf40521d7c2e3c5a25f21c98e9965e0c4c851c0571614e14a815dab9fb` |
| `USBDRV/audio/nt-x86/rdcuaud.sys` | 130528 | `e058648807081cac397b5392e733617513d09e0d3f3504589467b3628a72e42e` |
| `USBDRV/cdc/nt-x64/rdcucdc.inf` | 8099 | `2a9793e0d1e30729ca2c984ae07e80089894a67e45b4452fe824f543dec1dc95` |
| `USBDRV/cdc/nt-x86/rdcucdc.inf` | 8099 | `2a9793e0d1e30729ca2c984ae07e80089894a67e45b4452fe824f543dec1dc95` |
| `USBDRV/cdc/nt-x86/rdcucdcm.inf` | 8450 | `0a99f451d9418619d72b8cbcbf43847aec04ebee611aefc6b9b498874f7377ef` |
| `USBDRV/floppy/98-me/rdcuflp9.inf` | 1332 | `2bc7cc8a281468a823f46f40307caaf5d80ca5d59510463ecab0f4fc8fac3190` |
| `USBDRV/floppy/98-me/rdcuflpm.inf` | 1240 | `566af1144857fcedaf8395b39def413a792d6f9a867d8cf6b7bb9290b1ba5246` |
| `USBDRV/gamepad/98-me/rdcupad.sys` | 27136 | `298c556776ca5fc1a3a050eb1fe086f1084f0c62e137cfa9aa1caf3f92e04e3d` |
| `USBDRV/gamepad/98-me/rdcupad9.inf` | 11079 | `4c4d1a1867407004f93603980f2cd3e033f744061714dc767780f55b34fd758b` |
| `USBDRV/gamepad/nt-x64/rdcupad.cat` | 2379 | `6338084aba4161ffbc76bdd5e88ff924390ea1f1b22d60713ad6cbe1b7283c6a` |
| `USBDRV/gamepad/nt-x64/rdcupad.sys` | 36936 | `524625116cbab7ffc87ca8a042e14128af61b893a03686e573a6db7599372acb` |
| `USBDRV/gamepad/nt-x64/rdcupadx.inf` | 7889 | `6675e8a8942b1ccf2acda5603abe8b524a95eec097358e0f99b13c6616084881` |
| `USBDRV/gamepad/nt-x86/rdcupad.sys` | 27136 | `298c556776ca5fc1a3a050eb1fe086f1084f0c62e137cfa9aa1caf3f92e04e3d` |
| `USBDRV/gamepad/nt-x86/rdcupad2.inf` | 11063 | `4d2db6c6bb4e975b4f05cee391ac78d6d173d0768b1703de862330967162abd3` |
| `USBDRV/gamepad/nt-x86/rdcupadx.inf` | 7889 | `6675e8a8942b1ccf2acda5603abe8b524a95eec097358e0f99b13c6616084881` |
| `USBDRV/midi/98-me/rdcumidi.inf` | 5356 | `09b813efe2c818d03c079386a3ef1a524cee6462c7bd3b8656582f4a716e25b6` |
| `USBDRV/midi/98-me/rdcumidi.sys` | 55584 | `9abbc29359909a75577d2c178112534880c34414fe014f221e90c0bcfaa5754c` |
| `USBDRV/midi/nt-x64/rdcumidi.cat` | 2381 | `4816e23c48017581b20c4a025cf058add40f89925125041c1ba6155075b5eee2` |
| `USBDRV/midi/nt-x64/rdcumidi.inf` | 5356 | `09b813efe2c818d03c079386a3ef1a524cee6462c7bd3b8656582f4a716e25b6` |
| `USBDRV/midi/nt-x64/rdcumidi.sys` | 67656 | `e6c3922730a600d2479b50d1cbb4952a8236d40acea6798f2b427f121020213f` |
| `USBDRV/midi/nt-x86/rdcumidi.inf` | 5356 | `09b813efe2c818d03c079386a3ef1a524cee6462c7bd3b8656582f4a716e25b6` |
| `USBDRV/midi/nt-x86/rdcumidi.sys` | 55584 | `9abbc29359909a75577d2c178112534880c34414fe014f221e90c0bcfaa5754c` |
| `USBDRV/network/nt-x64/rdcurnds.inf` | 2873 | `8fdc47920731d8bfb3756d1cec443055689df6b9ce5c52b40d73702f2aa4ae3e` |
| `USBDRV/network/nt-x86/rdcurnds.inf` | 2873 | `8fdc47920731d8bfb3756d1cec443055689df6b9ce5c52b40d73702f2aa4ae3e` |
| `USBDRV/printer/98-me/rdcuprmn.dll` | 28672 | `20d817a2dde385eb6fe727e1faff6c1b4b2445918b6d5f59f21e1a7f179733d6` |
| `USBDRV/printer/98-me/rdcuprn.inf` | 2655 | `d1b5e0b17026690785d92fad7412108a29892f022fd5275742ecd12fdbfd0d91` |
| `USBDRV/printer/98-me/rdcuprn.sys` | 45504 | `7014fdaf7c20e2cbc69ac1c4ad4fa655453d92f38b644e550377bb0e5780d04b` |
| `USBDRV/printer/98-me/rdcuprnm.inf` | 1114 | `1831bd95c7f09486272da58c29ad2f3ae8c6743a8be84c10df58efcc2c82e6f5` |
| `USBDRV/ptp/98-me/rdcuptpm.inf` | 1965 | `4e090101ff856db0cb8c60af695dcf0c982132fe0b82155e35f47cdaa70ceec3` |
| `USBDRV/rdc-usb-function-drivers.cer` | 936 | `f1184b06ba9b03804bcb20a1df0a4519831e3a20f03524665face9be7fdd1904` |
| `USBDRV/serial/98-me/rdcuser.sys` | 73568 | `14b7608d506198174dbb8ce998beaafa0c7ca3e9779d6495febf54cafe584645` |
| `USBDRV/serial/98-me/rdcuser9.inf` | 10877 | `b28ad00f7c9dc37644c8202b172406f7e6a40382990ace22e8cb3b6ab9a0303d` |
| `USBDRV/serial/nt-x86/rdcuser.sys` | 73568 | `14b7608d506198174dbb8ce998beaafa0c7ca3e9779d6495febf54cafe584645` |
| `USBDRV/serial/nt-x86/rdcuser2.inf` | 2644 | `cdb774819bf195187751b871e11664579c682efcecb115d009b59f7f484efcd0` |
| `USBDRV/storage/98-me/rdcumsc.sys` | 215776 | `54b12c4fa43fed1150c6f0eeee28599f0843ee682955175001b36a43a6e96eb7` |
| `USBDRV/storage/98-me/rdcurtsm.inf` | 2397 | `7ccedb3e741be475a5f7012417aa7987ff8fbd5ddb8894fca2fce77c1d80b87b` |
| `USBDRV/test/uac1/98-me/README.TXT` | 1330 | `7a6ee9402a5f10010a28c92a88599a5fd7bb9ec3bf2fbb9151b38134553f006c` |
| `USBDRV/test/uac1/98-me/rdcuuac1.inf` | 4085 | `6f6e0ca2cffaf61133dc7b4cb1fb58d51dc86a0bc5a53421841146a3d7074c7b` |
| `USBDRV/test/uac1/98-me/rdcuuac1.sys` | 68928 | `a8c9f27e515ab16d95f2c594e32e8ad531c290a8de51c56c25e60c3e32c57517` |
| `USBDRV/uas/98-me/rdcuas.inf` | 5625 | `232523dcccbd87829d39f3848863b8aab5e823a1eb7a3622b3cb81d58097f21e` |
| `USBDRV/uas/98-me/rdcuas.sys` | 160224 | `6d53fc35e9133825a45497f358cdcfb7f8e7135966d491f474f993bff71ef1ac` |
| `USBDRV/uas/98-me/rdcuasio.inf` | 2089 | `810cee99b9b8dcf92fa71ffa04de65fde8bde5eeaa3af3047909403063bd49a2` |
| `USBDRV/uas/98-me/rdcuasio.pdr` | 7849 | `0defb4f12512819d5f578ced6f21b85f8a8e751cd8253e3e410b8a0775c4ac44` |
| `USBDRV/uas/nt-x64/rdcuas.cat` | 2373 | `8d5f1928a1ab5ebd0e67bc41d515332792377572331785dc1705691b6823db5f` |
| `USBDRV/uas/nt-x64/rdcuas.inf` | 5625 | `232523dcccbd87829d39f3848863b8aab5e823a1eb7a3622b3cb81d58097f21e` |
| `USBDRV/uas/nt-x64/rdcuas.sys` | 141384 | `28b218a9d3d64a946ee1f7ba91824af35fa015c5cc479b0c356665f1d4a6bb53` |
| `USBDRV/uas/nt-x86/rdcuas.inf` | 5625 | `232523dcccbd87829d39f3848863b8aab5e823a1eb7a3622b3cb81d58097f21e` |
| `USBDRV/uas/nt-x86/rdcuas.sys` | 160224 | `6d53fc35e9133825a45497f358cdcfb7f8e7135966d491f474f993bff71ef1ac` |
| `USBDRV/video/98-me/rdcucam.exe` | 28672 | `6fa81bc443f36684e752e78bd86a23de825a3108a515952b2ac895c87112229f` |
| `USBDRV/video/98-me/rdcuvdu.inf` | 4464 | `01fceb5c2c07c47b73fd8f48a9c6914addf1125e2754522136664cc2a34d490b` |
| `USBDRV/video/98-me/rdcuvdu.sys` | 58688 | `36d78c3780963105fc687b1177008f6983100cdc4cfb94f724e65543c1b28bd2` |
| `USBDRV/video/nt-x86/rdcucam.exe` | 28672 | `6fa81bc443f36684e752e78bd86a23de825a3108a515952b2ac895c87112229f` |
| `USBDRV/video/nt-x86/rdcuvdu.inf` | 4464 | `01fceb5c2c07c47b73fd8f48a9c6914addf1125e2754522136664cc2a34d490b` |
| `USBDRV/video/nt-x86/rdcuvdu.sys` | 58688 | `36d78c3780963105fc687b1177008f6983100cdc4cfb94f724e65543c1b28bd2` |
| `nt-x64/cm/rdcucm.cat` | 2358 | `ebd2f51c9c434f66abdcd0d38416cd6bdce9fbd61e1c025b7c596f1ddbd7fced` |
| `nt-x64/cm/rdcucm.inf` | 13286 | `a500bc51a4fa36517b3455b6aacdc9ba75d364cf38c8c1d085e2397f5a04bf41` |
| `nt-x64/cm/rdcucm.sys` | 720952 | `d55c32205f8d0b7502ceebe02eae9e7343181d1be5b78ff2157799bd08b5011c` |
| `nt-x64/cm/rdcucmf.cat` | 2360 | `b296dab814ec7e427cf07ef97710d3cc5fe815266697a5d5edecdcead093844b` |
| `nt-x64/cm/rdcucmf.inx` | 10499 | `ef02391c629704b797b45ca7f8e03fbbb97a62f59e9f78cf6fcb09d782574f4d` |
| `nt-x64/cm/tbnet/rdcunet.cat` | 2694 | `8748679615abf1b6ea081fc9bc5b2c6932eb7757ab27c8f2ef09d25273f0d485` |
| `nt-x64/cm/tbnet/rdcunet.inf` | 3679 | `cab9c271fba86913a5eb6fc17317d4a414c28123cd60df9824d521120431c879` |
| `nt-x64/cm/tbnet/rdcunet.sys` | 23608 | `e202ed822bd314c623a91de6819afb09dd653cb3a57b14e7c7af3611cd786931` |
| `nt-x64/cm/tbnet/rdcunet6.sys` | 25144 | `4b2f5bdf245bdf6d2d762d4c2d3311ae9aa83e3babf55949db6569507554413c` |
| `nt-x64/rdcuflpn.inf` | 1291 | `b79a97a072bdf186825af43b3949ec1195116c2de6c1ef94835f883b3fc76afe` |
| `nt-x64/rdcutest.cer` | 926 | `c7b3709529cb8defea354bed49969bb1df6928ad1e128662eb40e70c262b0fff` |
| `nt-x64/rdcuxhci.cat` | 2366 | `ee22159473fa4f5e2a9dde78906801cec8eefdfbb2b013e98d62a449184eb66f` |
| `nt-x64/rdcuxhci.inf` | 12497 | `cf1ed04f28ef3908c7cb02ec21cdb1d907c5c03fe745b340b622f82c1da25fb4` |
| `nt-x64/rdcuxhci.sys` | 663608 | `c7b24afc20173b6a21172d1cd3881db5c54c8ec1e388361c992a288a0d4a52bd` |
| `nt-x86/cm/RDCUPFW.SYS` | 13564 | `d28139b54fa4d1cdf0b18328d3215dfb82163d9d7f2b91aff7939068e618d484` |
| `nt-x86/cm/rdcucm.inf` | 17593 | `2071143b675290902acf8d6e6b80fefb66589060d9f782c3a8be838d64c3b337` |
| `nt-x86/cm/rdcucm.sys` | 697035 | `62f3da0376f76d7ddca9ba8a250da7f0354cf8d43011d46119db0f4c3a427964` |
| `nt-x86/cm/rdcucmf.inx` | 11569 | `499302f5f1790dd1eed0900c062f37f25de7f4ac5659f86d82acbb61ccf18fb0` |
| `nt-x86/cm/rdcuhlpr.sys` | 14208 | `c64800845c690af41cfb8a45e14a9afe19c7f354d035220f0ecdd97301768380` |
| `nt-x86/cm/tbnet/rdcunet.inf` | 5624 | `03ca04762c2cc4ef85646637fb28270eab8418f74a3eec5d4e03e6d4c181d96c` |
| `nt-x86/cm/tbnet/rdcunet.sys` | 20364 | `8f9f973460c1644d828463cc7f886878e4dbaa652243cf458876f0748c664d99` |
| `nt-x86/cm/tbnet/rdcunet6.sys` | 18432 | `59527eb8348945175a73a483d964829d3734f87d35133500b29dc78232974385` |
| `nt-x86/rdcuehci.inf` | 7418 | `4fe8a8a4f8ee6d5b8157f770ff742c6370b764a4ad8eae5fdaa3f9fab5c6f1e3` |
| `nt-x86/rdcuehci.sys` | 238765 | `0f3401546e18140d1f2c51d4f3d7d4bc2d391b8447b9fd31c9034ba752e2cfd5` |
| `nt-x86/rdcuflpn.inf` | 1291 | `b79a97a072bdf186825af43b3949ec1195116c2de6c1ef94835f883b3fc76afe` |
| `nt-x86/rdcuhlpr.sys` | 14208 | `c64800845c690af41cfb8a45e14a9afe19c7f354d035220f0ecdd97301768380` |
| `nt-x86/rdcuxhci.inf` | 49215 | `695a138836e17f07fd3c59f11d8c361f6f8b1c50be8b95156704ffd39a1cea3b` |
| `nt-x86/rdcuxhci.sys` | 599181 | `d7f0e33e845fe9acedf749bec48a591a5e692a6a3556ebc780907f3d9d951259` |
| `otherpkgs.txt` | 7997 | `357a170904d10db582a88fe498da668e61e7f169aea7899316c97ee437c4587f` |
| `readme.txt` | 21336 | `21117d68e053306de857e00b4ee5e7b785cc88612930fab06cac45d2f8a17deb` |
| `tools/rdcuinst/RDCUDI.EXE` | 19014 | `8d0ef2091927fd5bd4693efa5856cf1f149645b95b1522f854b35e59959bf6d0` |
| `tools/rdcuinst/RDCUFIN.EXE` | 520192 | `96aecf2a4b0b25b422956f511db79a58be1718eb262ffb6ad577e19107f077cb` |
| `tools/rdcuinst/RDCUFN64.EXE` | 784384 | `d121ac234034eb9976bb6686607cd2649edba28e44146cbe0a97e476ae5d1a7d` |
| `tools/rdcuinst/RDCUIN64.EXE` | 1492480 | `c722e1136a264393b7826d20eaaf996df28232204a1c5a74b3dde10fc4b969a5` |
| `tools/rdcuinst/RDCUINST.EXE` | 970752 | `0f7df334e9d005618db404f25892ee98a4c8c33e227aab44fd4bd3117b1d8e09` |
| `tools/rdcuinst/RDCUSC64.EXE` | 1460224 | `777fed013b54d8e93eb9a28b2c1a741777966165ac2fc502a7b27f9dcab37957` |
| `tools/rdcuinst/RDCUSCR.EXE` | 946176 | `dc06953851313915b320f49d9938c9beadaf4b18c64869176abf40f43245972d` |
| `tools/rdcuinst/RDCUWIZ.EXE` | 1077248 | `c2c87b3b3433c25b45cf6279f02f34146c87cef6962f0f6d4bf2d1c66a97ccbf` |
| `tools/rdcuinst/RDCUWZ64.EXE` | 1632768 | `1d94518bd2172581d5a4fa2069ef5b6593e8f8acc76f13ed0b4a6887a999d97a` |
| `tools/rdcuinst/README.TXT` | 47907 | `554b0e54d71e481f36b339b83f5eb31fb7df8df3af3d90715661c6de15c6c86a` |
| `tools/rdcumark/RDCUMARK.EXE` | 184320 | `c4d8be9a99283a5185c3e304dcd72c2358d83a3a06688af525e02b40c752c3e3` |
| `tools/rdcumark/RDCUMK64.EXE` | 214016 | `5480a825599c39eedc0410d6c55ca6c9e8401ed914d9fd77d1df6155c05f7de6` |
| `tools/rdcumark/README.TXT` | 4609 | `88af6632957108941890b8e4fb89ed287a105f9d45aae0fc85e85c63bcb7ddc9` |
| `tools/rdcuqual/RDCUQUAL.EXE` | 178494 | `5f599534e79447f403431d4c449a14ae2474b6522507bf5cb144513a42c9ebe8` |
| `tools/rdcuqual/RDCUQUAL.TXT` | 41197 | `75cf085439f754989f1b4191630e7b1346f7212a736253046e02d3aa322bc71f` |
| `tools/rdcutree/RDCUTR32.EXE` | 774144 | `dd4bfe085dcd0527c8384600c6bf275850bddc061c2df92942370719993c9984` |
| `tools/rdcutree/RDCUTR64.EXE` | 1043968 | `da8d1053d58c75164807120588ace4b03ef7ef7bd05da61551950cfe671f915f` |
| `tools/rdcutree/README.TXT` | 37386 | `e19d07f16b86860b65efa58b5087ed6aed4a16a86d16348d814d602bf052df57` |

## Release 0.1.4.0

[releases/0.1.4.0/](0.1.4.0/) holds the exact files from the base download.

- Release source (rdc-usb-windows) is commit `9608b7a0f12e7a4b4728ee93b24b0cd4ff74a621`.
- Release scope is `98-up`.
- rdc-usb-core (xHCI) is pinned at `d3d0edf6ee32174c917945015434dc88ed1f86a0`.
- rdc-usb-core (EHCI) is pinned at `d3d0edf6ee32174c917945015434dc88ed1f86a0`.
- rdc-usb-function-drivers is pinned at `40dff0cd3a0c5043ac0d1558dcfb34e9a85736ed`.

GATES ACCEPTED WITH EXCEPTIONS.

The install gate ran on the signed download (SHA-256 `29744709ae2495c04f8b34c700372b2ce90a14d97bf32e6462b83117b901bb26`). All ten required legs passed, judged with the install suite of commit `78f430256b7733d8d725ccbd50db59a5d4c735e4`. The maintainers did not run the stress and upgrade gates for this release and accepted that as the gate's exception. Four legs passed on a second run. 98se-uas was rerun after the run's site file named its disc image without a folder. me was rerun on another host after the first host stalled after its first restart. 7-x86 and 10-x86 were rerun after their expected file lists were corrected to what Setup installs; their first runs failed only that list.

Windows x64 signing certificate thumbprint `72631CD4C2BBFE8D2B9DC2128ED4F7147C363C55`.

| Download | Bytes | SHA-256 |
|---|---:|---|
| `rdc-usb-windows-0.1.4.0.zip` | 9381956 | `29744709ae2495c04f8b34c700372b2ce90a14d97bf32e6462b83117b901bb26` |

Compared with snapshot 0.1.3.0: 10 unchanged, 0 added, 0 removed, 116 changed.

| Path | Bytes | SHA-256 |
|---|---:|---|
| `98-me/RDCUMSBT.TXT` | 392 | `46b0d7810e1d9f03e5739e3c69ed53e7f3eaa2c230f8764a676be5a4707713d9` |
| `98-me/cm/RDCUPFW.VXD` | 12353 | `77f30ca7a003e3bdd4dcccd1cfc0657f6f344ecb35943f3e638220e97112a3e5` |
| `98-me/cm/rdcucm.inf` | 17593 | `afe4035c9cc8c5550c9e89cea9def213f6e254933bac7c6a943a671c3a60f333` |
| `98-me/cm/rdcucm.sys` | 697035 | `9d316f17a3a2a8c9500f1630e79f7d804bfca51bc75ee77c59ec7beb9ee930c0` |
| `98-me/cm/tbnet/rdcunet.inf` | 5624 | `5a890f710d9786ac1cd570e0eccb7eaa0dcc4350dc34721a440c0f7168563d9d` |
| `98-me/cm/tbnet/rdcunet.sys` | 20364 | `38482d6f5d24a5928499b7249b48ce9462a9e7625c4cb2e6f61e22eefe4bca33` |
| `98-me/fe/rdcuxhci.inf` | 48796 | `f9b4c6487a4344fad15b9c6cb6d4f74e15f38f63951393f9df1ea190adf7e91b` |
| `98-me/rdcuehci.inf` | 7418 | `87230686d68db0db9680f0e90babe7ae48bd2544cf1e0621b165e6acf6b50ac5` |
| `98-me/rdcuehci.sys` | 238765 | `7d0fa2d7f488c7d84159603af280e05653450ffc9c7faeab7ea200865e44e955` |
| `98-me/rdcumsc.inf` | 3899 | `305119a8e93aa87520132766871fe516b390eac04ba11f5dbab9d7c91afce8e5` |
| `98-me/rdcumsc.sys` | 245856 | `44db191ad17abba334c00ebc738849ca2336a0a7d6ac4b3258264ce14cd1d174` |
| `98-me/rdcumsio.inf` | 2004 | `2d963ab128974bf99efe904e1d6ede040feaf319c5c6f0690cbfc749b605b980` |
| `98-me/rdcumsio.pdr` | 15251 | `7e67044038647cd36bb9ba80d7f735eeb02d6f708b6cb1a81b8fe7a24de070f1` |
| `98-me/rdcuxhci.inf` | 49281 | `252260368cc62610c5da7304caf58b456a5c444d96ee6ba8fc1ad0c0eda89161` |
| `98-me/rdcuxhci.sys` | 605981 | `b3d32f6ee32e508f7e237410f0e43659c41fbd0f64b5b9247056cb43ceb2d53a` |
| `INSTALL.BAT` | 5104 | `23a5e001f2d96ac02bc7af64c9afb7833d27b8591f1baa026f6d2b1a59ff901e` |
| `LICENSE` | 18431 | `189b1af95d661151e054cea10c91b3d754e4de4d3fecfb074c1fb29476f7167b` |
| `LICENSE-docs.md` | 2752 | `0d80b1bc69363ea26a544b8f0b0d46539b90ffbd50894b098358381ee59968a1` |
| `SETUP.EXE` | 81920 | `9d3c0f33d0f5c328bd342ce80596b4d86be67da240d01f090a66af286752f0f7` |
| `SHA256.TXT` | 11846 | `ebbd3a166614d831e11e23be302f7c76302b83e62ccd340380113b3c37475e4c` |
| `USBDRV/audio/98-me/rdcuaud.inf` | 11763 | `066ac63dfccf5e37046809c5174994dfcbf98cf93bedfd9b87b42656011184fd` |
| `USBDRV/audio/98-me/rdcuaud.sys` | 130784 | `9a9f8d1071f18e861611d9ad854f399d87b3a5dc955e8906d2a9c1ca5cbcacda` |
| `USBDRV/audio/nt-x64/rdcuaud.cat` | 2377 | `1006e5de051a32a30c4e8882702247b02783b781f92e1b2f5d106f5d9efc1933` |
| `USBDRV/audio/nt-x64/rdcuaud.inf` | 11763 | `066ac63dfccf5e37046809c5174994dfcbf98cf93bedfd9b87b42656011184fd` |
| `USBDRV/audio/nt-x64/rdcuaud.sys` | 168520 | `e1abcfe4c37acb8c890c6ab1fb4321cfd564a648c33bc16b165b39b3006d094d` |
| `USBDRV/audio/nt-x86/rdcuaud.inf` | 11763 | `066ac63dfccf5e37046809c5174994dfcbf98cf93bedfd9b87b42656011184fd` |
| `USBDRV/audio/nt-x86/rdcuaud.sys` | 130784 | `9a9f8d1071f18e861611d9ad854f399d87b3a5dc955e8906d2a9c1ca5cbcacda` |
| `USBDRV/cdc/nt-x64/rdcucdc.inf` | 8099 | `0b55c3f330962e0e777525c421fdce889a35c2468d5fee16db5a390bfe40e1ea` |
| `USBDRV/cdc/nt-x86/rdcucdc.inf` | 8099 | `0b55c3f330962e0e777525c421fdce889a35c2468d5fee16db5a390bfe40e1ea` |
| `USBDRV/cdc/nt-x86/rdcucdcm.inf` | 8450 | `cff7400b001e49b619546e5cd6ff63359e1b336da7974b69b7b2565f238851be` |
| `USBDRV/floppy/98-me/rdcuflp9.inf` | 1332 | `99e7d36ad98ed7079f018d8d9d91de1b3c00cd48c2ec6dbb827a4b9d8aa485b2` |
| `USBDRV/floppy/98-me/rdcuflpm.inf` | 1240 | `3711dab2c6f73ef1240f4ab0c558f4ff8c818211ebfc047123960b90096eb3c7` |
| `USBDRV/gamepad/98-me/rdcupad.sys` | 27136 | `7ff491c8daf40d9a3b148dae188cb9d4012b4ee4ac5b05bcddeac2b054ec371f` |
| `USBDRV/gamepad/98-me/rdcupad9.inf` | 11079 | `e3b980f5c1a05b86611fe6d9d0f7823158177b1fdcfbcb854887e12d0af00e77` |
| `USBDRV/gamepad/nt-x64/rdcupad.cat` | 2379 | `12c0b8cd53431a424958278e504ef1f96dfe56aebdc1f974fa53b8c291ba0f15` |
| `USBDRV/gamepad/nt-x64/rdcupad.sys` | 36936 | `8447c5abb2e2d462848ff36c2268fa76a7c0f28e30905968c3d32a2c3e36eb13` |
| `USBDRV/gamepad/nt-x64/rdcupadx.inf` | 7889 | `9806f1d4f4fdf513f1bf745cc9fca1b11eaabd49ac3eec59d0e0d7732dcd3c5f` |
| `USBDRV/gamepad/nt-x86/rdcupad.sys` | 27136 | `7ff491c8daf40d9a3b148dae188cb9d4012b4ee4ac5b05bcddeac2b054ec371f` |
| `USBDRV/gamepad/nt-x86/rdcupad2.inf` | 11063 | `c7883f48de6829fd01e847b4fdf80dd5f70b27266cc09bb4f208455d26cee317` |
| `USBDRV/gamepad/nt-x86/rdcupadx.inf` | 7889 | `9806f1d4f4fdf513f1bf745cc9fca1b11eaabd49ac3eec59d0e0d7732dcd3c5f` |
| `USBDRV/midi/98-me/rdcumidi.inf` | 5356 | `ff2389cb68c94f747471e867779d33f7d459e5dc53f06226ed838acebf39dfee` |
| `USBDRV/midi/98-me/rdcumidi.sys` | 55840 | `a8b62e586ad023ba8fd69b980550470eb6366983efe930e341a612a2cf64070c` |
| `USBDRV/midi/nt-x64/rdcumidi.cat` | 2381 | `2461f8f5d81533cc042e4294f453a777c39c3f51d89c71de1d82bf207052683d` |
| `USBDRV/midi/nt-x64/rdcumidi.inf` | 5356 | `ff2389cb68c94f747471e867779d33f7d459e5dc53f06226ed838acebf39dfee` |
| `USBDRV/midi/nt-x64/rdcumidi.sys` | 67656 | `f604550d57ec6ded6d71600ce4294f2ce363a7f6f7e4f91fa84ffd1a9995bc95` |
| `USBDRV/midi/nt-x86/rdcumidi.inf` | 5356 | `ff2389cb68c94f747471e867779d33f7d459e5dc53f06226ed838acebf39dfee` |
| `USBDRV/midi/nt-x86/rdcumidi.sys` | 55840 | `a8b62e586ad023ba8fd69b980550470eb6366983efe930e341a612a2cf64070c` |
| `USBDRV/network/nt-x64/rdcurnds.inf` | 2873 | `5546e0ef5e365707bc93be1bafdd38ed91a67d466e335c97426073ae800c4c4c` |
| `USBDRV/network/nt-x86/rdcurnds.inf` | 2873 | `5546e0ef5e365707bc93be1bafdd38ed91a67d466e335c97426073ae800c4c4c` |
| `USBDRV/printer/98-me/rdcuprmn.dll` | 28672 | `8b464205fd08646f60f6d9dc1b736838a992fda7d82e9506ec109369772ae6bb` |
| `USBDRV/printer/98-me/rdcuprn.inf` | 2655 | `5e543d4c10bbdcaa3593a48f970aeaf7f5850154a6e5a6be7117c5c39e45ce18` |
| `USBDRV/printer/98-me/rdcuprn.sys` | 45760 | `41cdfb3000bb182706a8b49186cdd6a720ba4968dc54544445b13b091fea0168` |
| `USBDRV/printer/98-me/rdcuprnm.inf` | 1114 | `5079f426978131b7d30bbcfb3b0ecd40709d26109a253c5b0d33eca0d136bc92` |
| `USBDRV/ptp/98-me/rdcuptpm.inf` | 1965 | `10392c136e1b672448487ef4d5d38b29501c00ba2c2063b2c489b77d5f8cd84c` |
| `USBDRV/rdc-usb-function-drivers.cer` | 936 | `f1184b06ba9b03804bcb20a1df0a4519831e3a20f03524665face9be7fdd1904` |
| `USBDRV/serial/98-me/rdcuser.sys` | 73824 | `2fbadef0be13e9f2f071e59684bb4f9c2197a83856ccf89814d6979e8028e84b` |
| `USBDRV/serial/98-me/rdcuser9.inf` | 10877 | `7a5a73753c83d49d3ed503f51625a07ade5267df7eaafebd4fa8c3a85620508e` |
| `USBDRV/serial/nt-x86/rdcuser.sys` | 73824 | `2fbadef0be13e9f2f071e59684bb4f9c2197a83856ccf89814d6979e8028e84b` |
| `USBDRV/serial/nt-x86/rdcuser2.inf` | 2644 | `e5a762f8f8ec5d3469562eff70b1b694a7f47bb5939ce7a385af5061b9e1576a` |
| `USBDRV/storage/98-me/rdcumsc.sys` | 245856 | `44db191ad17abba334c00ebc738849ca2336a0a7d6ac4b3258264ce14cd1d174` |
| `USBDRV/storage/98-me/rdcurtsm.inf` | 2692 | `f4ab574d5566fe37e002d11114a8fd514bf0071df7ac156fe7728a15534c4678` |
| `USBDRV/test/uac1/98-me/README.TXT` | 1330 | `7a6ee9402a5f10010a28c92a88599a5fd7bb9ec3bf2fbb9151b38134553f006c` |
| `USBDRV/test/uac1/98-me/rdcuuac1.inf` | 4085 | `b0ff96b74952ed2916f0afe8d461f5983983708e7e602802a88deb1e94361cbf` |
| `USBDRV/test/uac1/98-me/rdcuuac1.sys` | 68928 | `be869de79f786172399ee5c97e44a5ddee9ff964db48c28aea7a9995d449adf1` |
| `USBDRV/uas/98-me/rdcuas.inf` | 5968 | `908d05d7eaff1cac9fbdc849422cfead3cacc559913b5d465552b8ae3c1be8fe` |
| `USBDRV/uas/98-me/rdcuas.sys` | 184320 | `f118165f9db1774ed6229ded12e9eccd2ed4f11f9131fbbb7c93a26468acb7d2` |
| `USBDRV/uas/98-me/rdcuasio.inf` | 2089 | `419e09d0146603f41ea622e435c037a4e8db060f06e363c1883abe2cb7fb5ce6` |
| `USBDRV/uas/98-me/rdcuasio.pdr` | 7849 | `624c460fd39269e9e3f3d09dee39e5858914a90cc93c6df9513af334e4faad33` |
| `USBDRV/uas/nt-x64/rdcuas.cat` | 2373 | `42bc7de9b1b499e85990aa8c580f5b4572423dfecc29c52f4d6b8bad2912a66d` |
| `USBDRV/uas/nt-x64/rdcuas.inf` | 5968 | `908d05d7eaff1cac9fbdc849422cfead3cacc559913b5d465552b8ae3c1be8fe` |
| `USBDRV/uas/nt-x64/rdcuas.sys` | 141896 | `48fbec62f8313a4a2d0438ef8045b50f98ddab527ea90965b6b06ae1daf9a0dd` |
| `USBDRV/uas/nt-x86/rdcuas.inf` | 5968 | `908d05d7eaff1cac9fbdc849422cfead3cacc559913b5d465552b8ae3c1be8fe` |
| `USBDRV/uas/nt-x86/rdcuas.sys` | 184320 | `f118165f9db1774ed6229ded12e9eccd2ed4f11f9131fbbb7c93a26468acb7d2` |
| `USBDRV/video/98-me/rdcucam.exe` | 28672 | `05525f875d05354579c4be6e7cd531a99e57d822b7ceccafe59dbf8dbd3dc77d` |
| `USBDRV/video/98-me/rdcuvdu.inf` | 4464 | `8de29635ade7dbf3722611d01050355b0b0dfdfdeca2c4be7a75d80f94911fec` |
| `USBDRV/video/98-me/rdcuvdu.sys` | 58976 | `aec04fe4879c25cd2e8ff03924c23f4ba7e1fcda84d8b11a3745ab3ffe97c9ef` |
| `USBDRV/video/nt-x86/rdcucam.exe` | 28672 | `05525f875d05354579c4be6e7cd531a99e57d822b7ceccafe59dbf8dbd3dc77d` |
| `USBDRV/video/nt-x86/rdcuvdu.inf` | 4464 | `8de29635ade7dbf3722611d01050355b0b0dfdfdeca2c4be7a75d80f94911fec` |
| `USBDRV/video/nt-x86/rdcuvdu.sys` | 58976 | `aec04fe4879c25cd2e8ff03924c23f4ba7e1fcda84d8b11a3745ab3ffe97c9ef` |
| `nt-x64/cm/rdcucm.cat` | 2358 | `4e828b5d2f0b492256a08a33b7a52bf0634623ac7d81081f60c8e9ba2a0dfab4` |
| `nt-x64/cm/rdcucm.inf` | 13286 | `f88ce6e6e6496856a76b02338d7bbc48bea6819ddf809731be9b0b82bccbd222` |
| `nt-x64/cm/rdcucm.sys` | 720952 | `def83fbf169dffd1993ddb1b061efc19cf242b98fb2ae0c24b5ca3197427cfba` |
| `nt-x64/cm/rdcucmf.cat` | 2360 | `0b9df103d92f19f33acb114b1f554f8f82525fdc059d1a7cb3412ad6466ba224` |
| `nt-x64/cm/rdcucmf.inx` | 10499 | `ae61f6ff17a16aa01be28f19a5e8f3d04faa6b329f6374baf5d80f92d3080c3b` |
| `nt-x64/cm/tbnet/rdcunet.cat` | 2694 | `cb7a345b12083b28820479738d98892603ac3baa62ed81de217153e6a3162287` |
| `nt-x64/cm/tbnet/rdcunet.inf` | 3679 | `40c240b40ed8b1c1f069030446b9c6b83944234ca07630b06319c0c4142b8636` |
| `nt-x64/cm/tbnet/rdcunet.sys` | 23608 | `672d2b9cbd8f0f9d007355d7c479a9d68540f08a8b68980355b415378d1bd063` |
| `nt-x64/cm/tbnet/rdcunet6.sys` | 25144 | `fb3286ef861e67fcd63bc917246328a84609bcbf7efde6d1c81f3e404a6dec69` |
| `nt-x64/rdcuflpn.inf` | 1291 | `414517262c206577c380439493e773e4aad5d1a6684986897656aebc1c0108cc` |
| `nt-x64/rdcutest.cer` | 926 | `c7b3709529cb8defea354bed49969bb1df6928ad1e128662eb40e70c262b0fff` |
| `nt-x64/rdcuxhci.cat` | 2366 | `0b04ffb2c2e5f716e0d6930f75e63c4878bad8469c062e4ee9f09b0bf281b7f7` |
| `nt-x64/rdcuxhci.inf` | 12530 | `48c45887674b21d23e5d9f9e95ac2bf7359692da9540d8e328e34a27986298ca` |
| `nt-x64/rdcuxhci.sys` | 679992 | `8ec3487d53e670eb5767d81bf1cac78d39576e01bc333c3e5aecaad9af7aa8a7` |
| `nt-x86/cm/RDCUPFW.SYS` | 13564 | `4312338ee4e58d02c29ffbfd8e37c01545f2de353c9e858f88e8692e5eb42c6b` |
| `nt-x86/cm/rdcucm.inf` | 17593 | `afe4035c9cc8c5550c9e89cea9def213f6e254933bac7c6a943a671c3a60f333` |
| `nt-x86/cm/rdcucm.sys` | 697035 | `9d316f17a3a2a8c9500f1630e79f7d804bfca51bc75ee77c59ec7beb9ee930c0` |
| `nt-x86/cm/rdcucmf.inx` | 11569 | `573d3f49a0a1f304c53e31dc7ceaae47aff826975471840f3363f46c3ef227dc` |
| `nt-x86/cm/rdcuhlpr.sys` | 6912 | `57ebe809e0fa9fc6f739ad6445f5b1e580822425fdd7ae090d538758b63050eb` |
| `nt-x86/cm/tbnet/rdcunet.inf` | 5624 | `5a890f710d9786ac1cd570e0eccb7eaa0dcc4350dc34721a440c0f7168563d9d` |
| `nt-x86/cm/tbnet/rdcunet.sys` | 20364 | `38482d6f5d24a5928499b7249b48ce9462a9e7625c4cb2e6f61e22eefe4bca33` |
| `nt-x86/cm/tbnet/rdcunet6.sys` | 18432 | `05f2f7ee2a67aa1c2a97e10342b8774592de32c62f96a1d3d3294b6fb6f6a225` |
| `nt-x86/rdcuehci.inf` | 7418 | `87230686d68db0db9680f0e90babe7ae48bd2544cf1e0621b165e6acf6b50ac5` |
| `nt-x86/rdcuehci.sys` | 238765 | `7d0fa2d7f488c7d84159603af280e05653450ffc9c7faeab7ea200865e44e955` |
| `nt-x86/rdcuflpn.inf` | 1291 | `414517262c206577c380439493e773e4aad5d1a6684986897656aebc1c0108cc` |
| `nt-x86/rdcuhlpr.sys` | 6912 | `57ebe809e0fa9fc6f739ad6445f5b1e580822425fdd7ae090d538758b63050eb` |
| `nt-x86/rdcuxhci.inf` | 49281 | `252260368cc62610c5da7304caf58b456a5c444d96ee6ba8fc1ad0c0eda89161` |
| `nt-x86/rdcuxhci.sys` | 605981 | `b3d32f6ee32e508f7e237410f0e43659c41fbd0f64b5b9247056cb43ceb2d53a` |
| `otherpkgs.txt` | 8153 | `2882cbb238ba2110a0407d261a59b2385951a9be88c844b08565187e91446584` |
| `readme.txt` | 23641 | `94aa32ab840faf0f96dc5b3f382255baa26225e47a74ab9d56d1c9cecebbbe29` |
| `tools/rdcuinst/RDCUDI.EXE` | 19014 | `e2f3730dc284f231b33dd074a2f31859c786d90e11fab3516c09b84f4f86b51a` |
| `tools/rdcuinst/RDCUFIN.EXE` | 524288 | `33b13360f34eaa16d212ef538e7366033c20ada06b27e2d114ceacf4fbbd8ce9` |
| `tools/rdcuinst/RDCUFN64.EXE` | 785920 | `0bedf00b3aef53e99538e07871d738acb43552d335b1a29c10fb9ad2582a9c6c` |
| `tools/rdcuinst/RDCUIN64.EXE` | 1494528 | `4d7c1c8ac6506be5c0d6e02a1c73d87592c3351f9f37757df6fb3dd5edc88729` |
| `tools/rdcuinst/RDCUINST.EXE` | 970752 | `0c4e179577f3737a3981780f65b8edc9f7e87a3fe27aa513d73d5f4f19ba13d3` |
| `tools/rdcuinst/RDCUSC64.EXE` | 1462272 | `a5b312034d1c0d3e088ea7bb8b9b41c0e73707c7a6d6fea8d02196799b11c7ca` |
| `tools/rdcuinst/RDCUSCR.EXE` | 946176 | `2e9346cf8d0983e37690e470f53d75346bd373de78070a24a8474abb911f067c` |
| `tools/rdcuinst/RDCUWIZ.EXE` | 1077248 | `ab2eec441c0a42e2c7dc7d644a897bb1b8e8b45fd06993a054996ec948ff5061` |
| `tools/rdcuinst/RDCUWZ64.EXE` | 1634304 | `09934e8961f5c86cbe08b2f19b2dcd6a386c69ec2c0904790d774f6c03839b18` |
| `tools/rdcuinst/README.TXT` | 47907 | `554b0e54d71e481f36b339b83f5eb31fb7df8df3af3d90715661c6de15c6c86a` |
| `tools/rdcumark/RDCUMARK.EXE` | 188416 | `f1c13da346a2008a8466a062b75183b286cb9f415b7a196af37e78eb5c2554bd` |
| `tools/rdcumark/RDCUMK64.EXE` | 216064 | `80f3fb0e2856da5e9b86016c6ffafe942e8eec9a2b04fa850444eb9943c19db1` |
| `tools/rdcumark/README.TXT` | 4609 | `88af6632957108941890b8e4fb89ed287a105f9d45aae0fc85e85c63bcb7ddc9` |
| `tools/rdcuqual/RDCUQUAL.EXE` | 178494 | `a9fcaa68a28e3af6017cd70371fef953a5b159802ab4e8f5f0ab511b25d03c3a` |
| `tools/rdcuqual/RDCUQUAL.TXT` | 41197 | `75cf085439f754989f1b4191630e7b1346f7212a736253046e02d3aa322bc71f` |
| `tools/rdcutree/RDCUTR32.EXE` | 778240 | `a7b4eaba1363689bc75739699bd898097529b175d67a7b2477b7a7f234523f74` |
| `tools/rdcutree/RDCUTR64.EXE` | 1049600 | `ae254bbd59d648cb0cd70d1729ace0e17d39e2085915c5ac050997e55af7ce8e` |
| `tools/rdcutree/README.TXT` | 37386 | `e19d07f16b86860b65efa58b5087ed6aed4a16a86d16348d814d602bf052df57` |

## Release 0.1.5.0

[releases/0.1.5.0/](0.1.5.0/) holds the exact files from the base download.

- Release source (rdc-usb-windows) is commit `88e9f7570f5f15b86b652114fd20fc5105d2e66e`.
- Release scope is `noboot`.
- rdc-usb-core (xHCI) is pinned at `d3d0edf6ee32174c917945015434dc88ed1f86a0`.
- rdc-usb-core (EHCI) is pinned at `d3d0edf6ee32174c917945015434dc88ed1f86a0`.
- rdc-usb-function-drivers is pinned at `70f45ec2ba73189fae90634089e33f5963d5939b`.

GATES PENDING.

The stress, upgrade and install gates are recorded against the signed download after the cut (release-cut.py record-gates).

Windows x64 signing certificate thumbprint `72631CD4C2BBFE8D2B9DC2128ED4F7147C363C55`.

| Download | Bytes | SHA-256 |
|---|---:|---|
| `rdc-usb-windows-0.1.5.0.zip` | 13689762 | `a1318719e109eabc8f140805b7e1c757647e2109fd82994660d5e76eaf5cb160` |

Compared with snapshot 0.1.4.0: 10 unchanged, 64 added, 9 removed, 107 changed.

| Path | Bytes | SHA-256 |
|---|---:|---|
| `95/RDCUPFW.VXD` | 12353 | `2328d6b2bb3a521201f30137348d9d17b5c4223496a2f26482f87bee132984e8` |
| `95/rdcucm.sys` | 697035 | `2e8e75695b1e94722d07a6225ec84b1ed29fbf54b01b3a033d3c88cbbc8d45ca` |
| `95/rdcucmw.inf` | 9812 | `1e7a45003aa6ff6ad5a4e0fea46a72c91c761da1ff8e7aae78cd43621f4bd0d4` |
| `95/rdcuehci.sys` | 239277 | `6ce368ad9f1f02dc589580302b375022a378cb839d3f2b27710801477e2f8b4b` |
| `95/rdcuehcw.inf` | 7401 | `59113d81df0e07fb41a4a336ab413162ff1729780710970261752f64def3c7ec` |
| `95/rdcupg.dll` | 8436 | `55d3fc0d1fd8ec41d2d896ad3bd1c1dfc3ffb65a8d8e9bdc656f4d99358aebb6` |
| `95/rdcuusbd.sys` | 6144 | `790cbd29155e01a85eea3575021fb3287dce73196b1f172e2b1ca5771104b594` |
| `95/rdcuxhci.sys` | 606381 | `613fd9e519d6cf339aac70b0a70476de45e1966d190dae556cd2b47b4b6e9698` |
| `95/rdcuxhcw.inf` | 26584 | `548282b31f5dc07327c55b902b264eba351d96897a9ed085e066fef96c42745c` |
| `98-me/RDCUMSBT.TXT` | 392 | `c5ec977fa24986db265800ae0c143051cf102a0e4a6217fe7cc72d70d2977ec0` |
| `98-me/cm/RDCUPFW.VXD` | 12353 | `2328d6b2bb3a521201f30137348d9d17b5c4223496a2f26482f87bee132984e8` |
| `98-me/cm/rdcucm.inf` | 17593 | `c92d565bb5fb73fa1e40d1036491eef0bf5d412f6e26e2f03d10d3e856dcca74` |
| `98-me/cm/rdcucm.sys` | 697035 | `2e8e75695b1e94722d07a6225ec84b1ed29fbf54b01b3a033d3c88cbbc8d45ca` |
| `98-me/cm/tbnet/rdcunet.inf` | 5624 | `f51a7ec1ee173d39a8a7c1255426388870976715b6c5231ded7ab7c807bfdd61` |
| `98-me/cm/tbnet/rdcunet.sys` | 20364 | `6605dac23a40d4f7215627b52e20367ff3c63f67e91e8ef53fde7a35da0ec584` |
| `98-me/fe/rdcuxhci.inf` | 48796 | `16ffe700a20c75978974a232330cb3d1e5284f673b15c99691e9c7a819d8a006` |
| `98-me/rdcuas.inf` | 5968 | `91e0f66532d593816f0adbdffc6ecca5de755300125f7722c64872b39b953f3d` |
| `98-me/rdcuas.sys` | 185344 | `e5648314e32660eca7f2100907911ee678d581105079e23ff984e114728ddb20` |
| `98-me/rdcuasio.inf` | 2089 | `6c07002c83ada279256e8f2feb2c4365c9cbd8706b68bb19efe22a0063b5371b` |
| `98-me/rdcuasio.pdr` | 7849 | `62ee7a0288d2105e3b0dba8468534af0fc21852a331c1f9c131262dd9c3d039f` |
| `98-me/rdcuehci.inf` | 7418 | `99c45a55ac062ca1ebec8dadf3964646b746786f1ae7a0a547f8d34b0983ad2c` |
| `98-me/rdcuehci.sys` | 239277 | `6ce368ad9f1f02dc589580302b375022a378cb839d3f2b27710801477e2f8b4b` |
| `98-me/rdcumsc.inf` | 3899 | `254b264140bb41ab5157f3f7a655f31e2a4c413073cf5bf173ad1030b958aaba` |
| `98-me/rdcumsc.sys` | 246912 | `d6d5c6678d322ceaf4d6cd0aed6182bed80ca28203656711fc16137b3bb48ab3` |
| `98-me/rdcumsio.inf` | 2004 | `5aa22313e1a4ed326408502578ab05dc0d5609c35740d4e9f89a5b1735edd113` |
| `98-me/rdcumsio.pdr` | 15251 | `fdf467733bbb11494844a82c2a4d639fe1498eaa4b64e4f3877b06ddc1f2c9dd` |
| `98-me/rdcuxhci.inf` | 49281 | `733ad60d27699ffb8fd838a7b9d62c86f6e32e6839dcd79879101298f2a6ae39` |
| `98-me/rdcuxhci.sys` | 606381 | `613fd9e519d6cf339aac70b0a70476de45e1966d190dae556cd2b47b4b6e9698` |
| `INSTALL.BAT` | 5104 | `23a5e001f2d96ac02bc7af64c9afb7833d27b8591f1baa026f6d2b1a59ff901e` |
| `INTEGRATE.TXT` | 6185 | `524ad5700a338333eeab14ac272a52a2efa9f2412b860978444d3f13556f7931` |
| `LICENSE` | 18431 | `189b1af95d661151e054cea10c91b3d754e4de4d3fecfb074c1fb29476f7167b` |
| `LICENSE-docs.md` | 2752 | `0d80b1bc69363ea26a544b8f0b0d46539b90ffbd50894b098358381ee59968a1` |
| `SETUP.EXE` | 78336 | `0366278fc788e9871bfd12583076d6cffdcb16222c09bfcf4ffb831673edb638` |
| `SHA256.TXT` | 16855 | `af6366d0f8eef8e6a1d9d341d1f6085fff8ac70d49291afa1d32796754c71d38` |
| `USBDRV/audio/95/rdcuau95.inf` | 1085 | `526961f3195ed72e8313ad20ed4c38b38be08bac5d752ce450495ea077aa8268` |
| `USBDRV/audio/95/rdcuaud.sys` | 131136 | `17d9202a297601dbc3c5f023f6a35c0a89a266451028c66e556b07ff3eade618` |
| `USBDRV/audio/98-me/rdcuaud.inf` | 11763 | `e4acfb71c202fdcbca330970f35ea6e71e93f92b63bdc447f86c2b75e8a4eb9e` |
| `USBDRV/audio/98-me/rdcuaud.sys` | 131136 | `0d1f12509e4671d002423d1fd2a58ce8415aae37f918246feee495cb0cb2687a` |
| `USBDRV/audio/nt-x64/rdcuaud.cat` | 2377 | `016aab552a42963fcb6098edd9ca60fd1f2f63aadf6e035359e88bb995db481f` |
| `USBDRV/audio/nt-x64/rdcuaud.inf` | 11763 | `e4acfb71c202fdcbca330970f35ea6e71e93f92b63bdc447f86c2b75e8a4eb9e` |
| `USBDRV/audio/nt-x64/rdcuaud.sys` | 168520 | `533e7e4d7e7975e79ca97c0374da06ebd08264f9c8e70147972e35411c2deb6c` |
| `USBDRV/audio/nt-x86/rdcuaud.inf` | 11763 | `e4acfb71c202fdcbca330970f35ea6e71e93f92b63bdc447f86c2b75e8a4eb9e` |
| `USBDRV/audio/nt-x86/rdcuaud.sys` | 131136 | `0d1f12509e4671d002423d1fd2a58ce8415aae37f918246feee495cb0cb2687a` |
| `USBDRV/audio/nt3-4/rdcuaud.sys` | 131136 | `17d9202a297601dbc3c5f023f6a35c0a89a266451028c66e556b07ff3eade618` |
| `USBDRV/audio/nt3-4/rdcuauwn.inf` | 1074 | `51bb55c053ef56654334c552b195fcf576c223610d6ad45446f55e5960c237dc` |
| `USBDRV/cdc/nt-x64/rdcucdc.inf` | 9625 | `369854c833548aae94db9ac1294bad82fde5cd5f54eeb43829a723c81ff2e820` |
| `USBDRV/cdc/nt-x86/rdcucdc.inf` | 9625 | `369854c833548aae94db9ac1294bad82fde5cd5f54eeb43829a723c81ff2e820` |
| `USBDRV/cdc/nt-x86/rdcucdcm.inf` | 8450 | `d1a61b747fa66195225c7d9107c4813890b1cd41ad16d3437fccb2dcd494510b` |
| `USBDRV/floppy/98-me/rdcuflp9.inf` | 1332 | `53288df30868ab3d0d944ffbe9adb976f3051200401c99e42271a080b8eec384` |
| `USBDRV/floppy/98-me/rdcuflpm.inf` | 1240 | `85ebd9f7f6dabcf5477720bd9a2ab307fba15df9a1a282abfbdcaaf89822e6d2` |
| `USBDRV/gamepad/98-me/rdcupad.sys` | 27136 | `f17a68ebebc7f3120e4ab0011c9ea75808171d915feb41cf6ac8e5902169f62b` |
| `USBDRV/gamepad/98-me/rdcupad9.inf` | 11079 | `64e2d49e605c4c1bc6f8406a343090664c00a36657d66930f6dd445debb332a1` |
| `USBDRV/gamepad/nt-x64/rdcupad.cat` | 2379 | `381ae6f41bc269b6dcf09452e0d452e72a4a7ffd8c22cc8cb5619216cdfaeb3f` |
| `USBDRV/gamepad/nt-x64/rdcupad.sys` | 36936 | `817c43344da548291dbd64c399e191b1686ef3820abc91874fb52daf03b0c7bf` |
| `USBDRV/gamepad/nt-x64/rdcupadx.inf` | 7889 | `1b52543ad2e8ceabb8e725a0750ed6986ee3ed73815dff8887379881d19b9a6f` |
| `USBDRV/gamepad/nt-x86/rdcupad.sys` | 27136 | `f17a68ebebc7f3120e4ab0011c9ea75808171d915feb41cf6ac8e5902169f62b` |
| `USBDRV/gamepad/nt-x86/rdcupad2.inf` | 11063 | `3d5657c984f066212fdca96dd2b854b048321e630e42d5d40beb241c80401eba` |
| `USBDRV/gamepad/nt-x86/rdcupadx.inf` | 7889 | `1b52543ad2e8ceabb8e725a0750ed6986ee3ed73815dff8887379881d19b9a6f` |
| `USBDRV/hid/95/hidclass.sys` | 56768 | `9078a31314985375f8ceb8cf2b49c261dadcb17956bf14f30bd5beb9b80c394b` |
| `USBDRV/hid/95/rdcuhdu.inf` | 3308 | `1b5b106428a1d83a74d908763435ae0eecd33a10ee12934d9736e5fc14374954` |
| `USBDRV/hid/95/rdcuhdu.sys` | 54688 | `a00c82334a5b52e975c6d07052411373e1a51b7afd985542ddc8d04447cd7969` |
| `USBDRV/hid/nt3-4/hidclass.sys` | 56768 | `9078a31314985375f8ceb8cf2b49c261dadcb17956bf14f30bd5beb9b80c394b` |
| `USBDRV/hid/nt3-4/rdcuhdu.inf` | 3308 | `1b5b106428a1d83a74d908763435ae0eecd33a10ee12934d9736e5fc14374954` |
| `USBDRV/hid/nt3-4/rdcuhdu.sys` | 54688 | `a00c82334a5b52e975c6d07052411373e1a51b7afd985542ddc8d04447cd7969` |
| `USBDRV/midi/95/rdcumd95.inf` | 642 | `07b0caef9747167e89e6616ce7fd84fb2f0f37e7a4fb1ef15e9cfe907dbeb0c2` |
| `USBDRV/midi/95/rdcumidi.sys` | 56192 | `1a6fc682c717bd4734eb1c07d8a0f15902f25a569343936a72374900992aed04` |
| `USBDRV/midi/98-me/rdcumidi.inf` | 5356 | `c5924c1f2b12e08bf9e7bd2afb995263fd5ad9efdc45ce1eb6a1fea8d09ca6b9` |
| `USBDRV/midi/98-me/rdcumidi.sys` | 56192 | `1b1f77c8a084b7f72399949c69810a60f0a20cafa8e911e5ebe1266c31934936` |
| `USBDRV/midi/nt-x64/rdcumidi.cat` | 2381 | `6b7ddeab632d40b57f88fe786502769a078a5b591789d261b318bc2eb142e09c` |
| `USBDRV/midi/nt-x64/rdcumidi.inf` | 5356 | `c5924c1f2b12e08bf9e7bd2afb995263fd5ad9efdc45ce1eb6a1fea8d09ca6b9` |
| `USBDRV/midi/nt-x64/rdcumidi.sys` | 68168 | `1d3db774c2116e1cee7515da3b5aa553be035129d51f4e1ff475340ef0eada61` |
| `USBDRV/midi/nt-x86/rdcumidi.inf` | 5356 | `c5924c1f2b12e08bf9e7bd2afb995263fd5ad9efdc45ce1eb6a1fea8d09ca6b9` |
| `USBDRV/midi/nt-x86/rdcumidi.sys` | 56192 | `1b1f77c8a084b7f72399949c69810a60f0a20cafa8e911e5ebe1266c31934936` |
| `USBDRV/midi/nt3-4/rdcumdwn.inf` | 686 | `815f401363d33740ce61db7bff1e501367dc70ff3bc6d8dcdb1647aa3ef93de5` |
| `USBDRV/midi/nt3-4/rdcumidi.sys` | 56192 | `1a6fc682c717bd4734eb1c07d8a0f15902f25a569343936a72374900992aed04` |
| `USBDRV/network/95/rdcunet.sys` | 20364 | `6605dac23a40d4f7215627b52e20367ff3c63f67e91e8ef53fde7a35da0ec584` |
| `USBDRV/network/95/rdcunetw.inf` | 1158 | `4511990aaacef0d0e80ef88a736c435fb7a909e9cc1aabfcf8814f5407f683a8` |
| `USBDRV/network/nt-x64/rdcurnds.inf` | 2873 | `1a9b1a9f4d4ce23da1b7fc0d0f8f9708878e1dac3c38e39c618930f9f9133aea` |
| `USBDRV/network/nt-x86/rdcurnds.inf` | 2873 | `1a9b1a9f4d4ce23da1b7fc0d0f8f9708878e1dac3c38e39c618930f9f9133aea` |
| `USBDRV/network/nt3-4/rdcunet.sys` | 20364 | `6605dac23a40d4f7215627b52e20367ff3c63f67e91e8ef53fde7a35da0ec584` |
| `USBDRV/network/nt3-4/rdcunetw.inf` | 1158 | `4511990aaacef0d0e80ef88a736c435fb7a909e9cc1aabfcf8814f5407f683a8` |
| `USBDRV/printer/95/rdcuprmn.dll` | 28672 | `1d3516b030c54d3c46b347cff62c5343946b525bda5f6a7b3c83a6b41933dfc1` |
| `USBDRV/printer/95/rdcuprn.sys` | 46080 | `87977447680b9495f9c4724e7be9650f7909ae93b9513b6b73a0a00fad062989` |
| `USBDRV/printer/95/rdcuprnw.inf` | 1348 | `ede4bf9843b860ac0b449c86b713b52364e3b3d353935608b57bb23c7fcf8147` |
| `USBDRV/printer/98-me/rdcuprmn.dll` | 28672 | `6696f39b0f9cd203ff19a6305b466339e8084db69d7debec8746f91db420a212` |
| `USBDRV/printer/98-me/rdcuprn.inf` | 2655 | `1026f8242ef888cb6efb4dc0a0311f858a2139c58d52a3723ee336202129330e` |
| `USBDRV/printer/98-me/rdcuprn.sys` | 46080 | `79d292e49e5a8815394449f0a5978ecca8a70a7b548778e4c87d6b37279a43c8` |
| `USBDRV/printer/98-me/rdcuprnm.inf` | 1114 | `aaad37e7febbb61ec8b3da48b3b921cb900a46021be21217af3c3df543add3a6` |
| `USBDRV/printer/nt3-4/rdcuprmn.dll` | 28672 | `1d3516b030c54d3c46b347cff62c5343946b525bda5f6a7b3c83a6b41933dfc1` |
| `USBDRV/printer/nt3-4/rdcuprn.sys` | 46080 | `87977447680b9495f9c4724e7be9650f7909ae93b9513b6b73a0a00fad062989` |
| `USBDRV/printer/nt3-4/rdcuprnw.inf` | 1348 | `ede4bf9843b860ac0b449c86b713b52364e3b3d353935608b57bb23c7fcf8147` |
| `USBDRV/ptp/98-me/rdcuptpm.inf` | 1965 | `9e9e9e17b91bb38f590bdfa40410daeaaed605b6dae7b0d4c513d0bc2fdc7815` |
| `USBDRV/rdc-usb-function-drivers.cer` | 936 | `f1184b06ba9b03804bcb20a1df0a4519831e3a20f03524665face9be7fdd1904` |
| `USBDRV/serial/95/rdcuser.sys` | 74432 | `cbdc2a0732926e2f1e97601adba231c1f17e2b4046b05cfdaddefe6b0c90a3e6` |
| `USBDRV/serial/95/rdcuserw.inf` | 5225 | `2a8684a29057ef4d75736f6cf28e875b82520585bcbfc106e19b1af95f802fbc` |
| `USBDRV/serial/98-me/rdcuser.sys` | 74432 | `30915d7f9992541c9cc4c4b757916da0da5f4f3c0f94224e34f00bd5770f5bb9` |
| `USBDRV/serial/98-me/rdcuser9.inf` | 11967 | `72bc027ee77426337148ca2a8adac9008288e18d44287b4701e340d254018f16` |
| `USBDRV/serial/nt-x86/rdcuser.sys` | 74432 | `30915d7f9992541c9cc4c4b757916da0da5f4f3c0f94224e34f00bd5770f5bb9` |
| `USBDRV/serial/nt-x86/rdcuser2.inf` | 2644 | `603021d13597b836c305f4b8dd3941f002ad5121d741d58f4cbc115256f0d2d2` |
| `USBDRV/serial/nt3-4/rdcuser.sys` | 74432 | `cbdc2a0732926e2f1e97601adba231c1f17e2b4046b05cfdaddefe6b0c90a3e6` |
| `USBDRV/serial/nt3-4/rdcuserw.inf` | 5225 | `2a8684a29057ef4d75736f6cf28e875b82520585bcbfc106e19b1af95f802fbc` |
| `USBDRV/storage/95/rdcumsc.sys` | 246912 | `23e6b3abd65eeb1c1ba2bccd537a9869e80eb9e050e635f9a2d2a9ce56f15be7` |
| `USBDRV/storage/95/rdcumscw.inf` | 4744 | `3a2ec664a991a5e1cd3d5bdaf32b356e3c9e9de36b3e833f726511912fe39b10` |
| `USBDRV/storage/95/rdcumsio.pdr` | 15251 | `fdf467733bbb11494844a82c2a4d639fe1498eaa4b64e4f3877b06ddc1f2c9dd` |
| `USBDRV/storage/95/rdcumsiw.inf` | 1114 | `98efc54c7311894d08986fdeb6e87ae12ba7595982dda44f79c1e9313f057be3` |
| `USBDRV/storage/98-me/rdcumsc.sys` | 246912 | `d6d5c6678d322ceaf4d6cd0aed6182bed80ca28203656711fc16137b3bb48ab3` |
| `USBDRV/storage/98-me/rdcurtsm.inf` | 2692 | `b4c851076cbc080880d542a3ba17ff8cdfdb325936764b1756d28acaed311d3e` |
| `USBDRV/storage/nt3-4/rdcumsc.sys` | 246912 | `23e6b3abd65eeb1c1ba2bccd537a9869e80eb9e050e635f9a2d2a9ce56f15be7` |
| `USBDRV/storage/nt3-4/rdcumscw.inf` | 4744 | `3a2ec664a991a5e1cd3d5bdaf32b356e3c9e9de36b3e833f726511912fe39b10` |
| `USBDRV/test/uac1/98-me/README.TXT` | 1330 | `7a6ee9402a5f10010a28c92a88599a5fd7bb9ec3bf2fbb9151b38134553f006c` |
| `USBDRV/test/uac1/98-me/rdcuuac1.inf` | 4085 | `aff981161f7386c3487425c2bb07a8791faefefdb290940f46b48481bd1571c7` |
| `USBDRV/test/uac1/98-me/rdcuuac1.sys` | 68928 | `6ecd0f9d8e8a28b5f3f6795da9af5358f9145dea45166b4ef87d03c105f167ce` |
| `USBDRV/video/98-me/rdcucam.exe` | 28672 | `fbf666ab63c6dd14b323e865017a3f37e963a90eff426b7b7cc908bddc3d2b6d` |
| `USBDRV/video/98-me/rdcuvdu.inf` | 4464 | `e598876f3864a01ec71ffba4b0aca8b09f9afc84d5dc864833651887556bfbd2` |
| `USBDRV/video/98-me/rdcuvdu.sys` | 59264 | `5982aa3462f91280891391658a211546777adab4d8da6b327878c7a4b07d4409` |
| `USBDRV/video/nt-x86/rdcucam.exe` | 28672 | `fbf666ab63c6dd14b323e865017a3f37e963a90eff426b7b7cc908bddc3d2b6d` |
| `USBDRV/video/nt-x86/rdcuvdu.inf` | 4464 | `e598876f3864a01ec71ffba4b0aca8b09f9afc84d5dc864833651887556bfbd2` |
| `USBDRV/video/nt-x86/rdcuvdu.sys` | 59264 | `5982aa3462f91280891391658a211546777adab4d8da6b327878c7a4b07d4409` |
| `nt-x64/cm/rdcucm.cat` | 2358 | `7d71aebbd612a04d4e2166a7825a8ccf39d7769d6239d8e5f486c210a2944cb1` |
| `nt-x64/cm/rdcucm.inf` | 13286 | `6027ff746f6fd5040643073011691c0e53997440a7dc9c34c0dcab681a294981` |
| `nt-x64/cm/rdcucm.sys` | 720952 | `5b2cc36da033687a5224dd1882510f243909f791a00776f723b90dbc512254c8` |
| `nt-x64/cm/rdcucmf.cat` | 2360 | `4c299757d6ed476943a9bc520bb6e071dcb8f56848f28e0af25b63a23b7b27ca` |
| `nt-x64/cm/rdcucmf.inx` | 10499 | `eb79bedeccb1fd365700140972d27443462f93d80fe88a1263cf952d81d878b1` |
| `nt-x64/cm/tbnet/rdcunet.cat` | 2694 | `8e1c890277d75da50f2e21a5b93753781f8b3a51ff0fe21df30c0a173f67e2b9` |
| `nt-x64/cm/tbnet/rdcunet.inf` | 3679 | `0a6e63e30bcccb3d564ab07c86e73eac7f0a8c12cf21849dfdcf4a5904b01e02` |
| `nt-x64/cm/tbnet/rdcunet.sys` | 23608 | `cd48ab1933f7d2be6e5bd5874f2aa6a4006565b901a446079b08a82c2145a9f4` |
| `nt-x64/cm/tbnet/rdcunet6.sys` | 25144 | `9d363f6fa0be110fb2393b7d1ba35a902c6969a9c3f9d204cf7940b0df6916bb` |
| `nt-x64/rdcuas.cat` | 2373 | `7f4e17f3a85efd929fb01c312be6d74829a6ca3f33ea67f75e04a84ca7a94e61` |
| `nt-x64/rdcuas.inf` | 5968 | `91e0f66532d593816f0adbdffc6ecca5de755300125f7722c64872b39b953f3d` |
| `nt-x64/rdcuas.sys` | 142408 | `e1a5ecbf719b3cf9ecac8617ad66ed183026b019f6bd325116458ee7edfdcde1` |
| `nt-x64/rdcuflpn.inf` | 1291 | `90eaa561a1773ec69b060865295e565e2cc59994c9779f353b0df019101ed5df` |
| `nt-x64/rdcutest.cer` | 926 | `c7b3709529cb8defea354bed49969bb1df6928ad1e128662eb40e70c262b0fff` |
| `nt-x64/rdcuxhci.cat` | 2366 | `787d8c3c5df5943b068c3575c3eb0529bb5bc556d07409670192cb66e0845001` |
| `nt-x64/rdcuxhci.inf` | 12530 | `baafa30f75e397eafe84e455787dc2ae5039dba2195a38f8ebea0b240498f1bb` |
| `nt-x64/rdcuxhci.sys` | 680504 | `ea8e452d7e69bff90f14c7133e15980af74f461e3916dc4766e26d29490506c8` |
| `nt-x86/cm/RDCUPFW.SYS` | 13564 | `e3e6af1325cf0ebd6b1cc84ae5c7fac1d480580cb3b002a3af05284981687bc4` |
| `nt-x86/cm/rdcucm.inf` | 17593 | `c92d565bb5fb73fa1e40d1036491eef0bf5d412f6e26e2f03d10d3e856dcca74` |
| `nt-x86/cm/rdcucm.sys` | 697035 | `2e8e75695b1e94722d07a6225ec84b1ed29fbf54b01b3a033d3c88cbbc8d45ca` |
| `nt-x86/cm/rdcucmf.inx` | 11569 | `07730ff3202a69f68cdf5dd8fcb2e03ada848335849508c9d9fddb8ecd93f225` |
| `nt-x86/cm/rdcuhlpr.sys` | 6912 | `c13e6fd6ace9e8af0ba499c13010a142265b35a35dfc7cff7b84a44df64007e8` |
| `nt-x86/cm/tbnet/rdcunet.inf` | 5624 | `f51a7ec1ee173d39a8a7c1255426388870976715b6c5231ded7ab7c807bfdd61` |
| `nt-x86/cm/tbnet/rdcunet.sys` | 20364 | `6605dac23a40d4f7215627b52e20367ff3c63f67e91e8ef53fde7a35da0ec584` |
| `nt-x86/cm/tbnet/rdcunet6.sys` | 18432 | `7adfe839186153f3ad56e1aa7170c7288b181d07c8da7167b75900b29497eb2d` |
| `nt-x86/rdcuas.inf` | 5968 | `91e0f66532d593816f0adbdffc6ecca5de755300125f7722c64872b39b953f3d` |
| `nt-x86/rdcuas.sys` | 185344 | `e5648314e32660eca7f2100907911ee678d581105079e23ff984e114728ddb20` |
| `nt-x86/rdcuehci.inf` | 7418 | `99c45a55ac062ca1ebec8dadf3964646b746786f1ae7a0a547f8d34b0983ad2c` |
| `nt-x86/rdcuehci.sys` | 239277 | `6ce368ad9f1f02dc589580302b375022a378cb839d3f2b27710801477e2f8b4b` |
| `nt-x86/rdcuflpn.inf` | 1291 | `90eaa561a1773ec69b060865295e565e2cc59994c9779f353b0df019101ed5df` |
| `nt-x86/rdcuhlpr.sys` | 6912 | `c13e6fd6ace9e8af0ba499c13010a142265b35a35dfc7cff7b84a44df64007e8` |
| `nt-x86/rdcuxhci.inf` | 49281 | `733ad60d27699ffb8fd838a7b9d62c86f6e32e6839dcd79879101298f2a6ae39` |
| `nt-x86/rdcuxhci.sys` | 606381 | `613fd9e519d6cf339aac70b0a70476de45e1966d190dae556cd2b47b4b6e9698` |
| `nt3-4/rdcucm.sys` | 697035 | `2e8e75695b1e94722d07a6225ec84b1ed29fbf54b01b3a033d3c88cbbc8d45ca` |
| `nt3-4/rdcucmf.inx` | 11569 | `07730ff3202a69f68cdf5dd8fcb2e03ada848335849508c9d9fddb8ecd93f225` |
| `nt3-4/rdcucmw.inf` | 9812 | `1e7a45003aa6ff6ad5a4e0fea46a72c91c761da1ff8e7aae78cd43621f4bd0d4` |
| `nt3-4/rdcuehci.sys` | 239277 | `6ce368ad9f1f02dc589580302b375022a378cb839d3f2b27710801477e2f8b4b` |
| `nt3-4/rdcuehcw.inf` | 7401 | `59113d81df0e07fb41a4a336ab413162ff1729780710970261752f64def3c7ec` |
| `nt3-4/rdcuusbd.sys` | 6144 | `790cbd29155e01a85eea3575021fb3287dce73196b1f172e2b1ca5771104b594` |
| `nt3-4/rdcuxhci.sys` | 606381 | `613fd9e519d6cf339aac70b0a70476de45e1966d190dae556cd2b47b4b6e9698` |
| `nt3-4/rdcuxhcw.inf` | 26584 | `548282b31f5dc07327c55b902b264eba351d96897a9ed085e066fef96c42745c` |
| `otherpkgs.txt` | 8153 | `2882cbb238ba2110a0407d261a59b2385951a9be88c844b08565187e91446584` |
| `readme.txt` | 24571 | `089679646fa22a01bbcba399255d8662ed4ce2d4dd83cb68d9110547f63ebef0` |
| `tools/rdcuinst/RDCUDI.EXE` | 19008 | `d4d17fc7b88148525819576ef522492b675b2975d499fa84cb54d8dbd10dc42e` |
| `tools/rdcuinst/RDCUFIN.EXE` | 647168 | `1b541e81e1e8682d77aab8f423108718c1332e78370c9a1a8175d30c38f5e622` |
| `tools/rdcuinst/RDCUFN64.EXE` | 993280 | `9f756d8f048ec6dd8128c2d4821090644db10a54a767d9a5b4559bd1d653e22c` |
| `tools/rdcuinst/RDCUIN64.EXE` | 1731584 | `ca40fd9d3051c45f13d1d90240e422c1f9347bb2e848098fa086e7b319ddc99c` |
| `tools/rdcuinst/RDCUINST.EXE` | 1099264 | `a7af45b7b2c1acd84902a21d0f1bf23c4cbf99ba5e518ad63d28d64516496df5` |
| `tools/rdcuinst/RDCUSC64.EXE` | 1699840 | `c6d443d120573e9125843c91aa6ce5cf4ff450f14f169a973054d818fe351f0e` |
| `tools/rdcuinst/RDCUSCR.EXE` | 1077760 | `2649a8b3dd65ac07df11b770938ddee3766132f917c6b4e4d6c097016aaab654` |
| `tools/rdcuinst/RDCUWIZ.EXE` | 1220608 | `060b77a290b5a4aa5f30727452f3b2680c1f77cdd667708de013118470875ba3` |
| `tools/rdcuinst/RDCUWZ31.EXE` | 1219584 | `481e3b950e9ccbd0b97081f8d7ba8adde12d73a79be6f6160b253a3304705f7a` |
| `tools/rdcuinst/RDCUWZ64.EXE` | 1871872 | `536866f090dad1f4fd836411609f8351ef42e2c6c9ec70940763d6ab6f998bab` |
| `tools/rdcuinst/README.TXT` | 48908 | `e2aa631de796cfd0e707c64f9d6547f7e547d97334dd148b2fd6cbaeda15df02` |
| `tools/rdcumark/RDCUMARK.EXE` | 188416 | `f07fd197b5cab05a387418e23e600d96d665eb3a81505c3e450ab67f54845282` |
| `tools/rdcumark/RDCUMK64.EXE` | 217088 | `660d337da2b0cc8291fd05f62980025626c08c8d13f63ccbc90ac0ba6ba1ecd8` |
| `tools/rdcumark/README.TXT` | 4609 | `88af6632957108941890b8e4fb89ed287a105f9d45aae0fc85e85c63bcb7ddc9` |
| `tools/rdcuqual/QUALREP.BAT` | 3017 | `8494302d3c1076805ea84cdc2302e50826c3627eebdeb9c21753a8da2133bf32` |
| `tools/rdcuqual/RDCUQUAL.EXE` | 178494 | `ee457f0a076a878e39faac4701f919e942820a6e1c3e84b06b561dfdae4128fc` |
| `tools/rdcuqual/RDCUQUAL.TXT` | 41197 | `75cf085439f754989f1b4191630e7b1346f7212a736253046e02d3aa322bc71f` |
| `tools/rdcutree/RDCUTR31.EXE` | 773632 | `9308f92c854388d06424307d299150e25c50409e8661b1b9e4d873e1dc7041e4` |
| `tools/rdcutree/RDCUTR32.EXE` | 778240 | `9e3128531002754e9ec79bc827af8aa286ba3d1910df29913335502ba5382ba3` |
| `tools/rdcutree/RDCUTR64.EXE` | 1052160 | `8b392ba6aba628cf06852c819af8b787e72c2869056e6f4bf7a6f196e7a15370` |
| `tools/rdcutree/README.TXT` | 37386 | `e19d07f16b86860b65efa58b5087ed6aed4a16a86d16348d814d602bf052df57` |

## Release 0.1.6.0

[releases/0.1.6.0/](0.1.6.0/) holds the exact files from the base download.

- Release source (rdc-usb-windows) is commit `82191f1fd5a99d91dfc15b6acf06dc4dae4c94ed`.
- Release scope is `noboot`.
- rdc-usb-core (xHCI) is pinned at `d3d0edf6ee32174c917945015434dc88ed1f86a0`.
- rdc-usb-core (EHCI) is pinned at `d3d0edf6ee32174c917945015434dc88ed1f86a0`.
- rdc-usb-function-drivers is pinned at `70f45ec2ba73189fae90634089e33f5963d5939b`.

GATES PENDING.

The stress, upgrade and install gates are recorded against the signed download after the cut (release-cut.py record-gates).

Windows x64 signing certificate thumbprint `72631CD4C2BBFE8D2B9DC2128ED4F7147C363C55`.

| Download | Bytes | SHA-256 |
|---|---:|---|
| `rdc-usb-windows-0.1.6.0.zip` | 13808167 | `dae70cef64eb055d6bbf720afe6764785f6d476cfed6a9c75445e92e8bd72c2d` |

Compared with snapshot 0.1.5.0: 74 unchanged, 15 added, 15 removed, 92 changed.

| Path | Bytes | SHA-256 |
|---|---:|---|
| `95/RDCUPFW.VXD` | 12353 | `ea239287f498f37a85c78b933c1c45179c0bc61139759196867aa03fd618f375` |
| `95/cm/rdcucm.sys` | 697899 | `655c1239e27995015e68f4180e09755fc659494be9e06329fa206ffee3e98854` |
| `95/cm/rdcucmw.inf` | 9812 | `7d4134c83395fedb27bff00f4eb269e855e9d136daffe4ec67bbb4e99541b4ca` |
| `95/cm/tbnet/rdcunet.sys` | 20364 | `714aeceb43a71d8460d8513d8196f9c19b47dc32a666b8da571ded08f3e19d92` |
| `95/cm/tbnet/rdcunetw.inf` | 1158 | `82d8093289215db680c008622b7990d9a8a0ef186f239dcb450c8095c217a370` |
| `95/rdcuehci.sys` | 239373 | `2f52f01e0fb9c9974d3e18f66c2dac0ac1fe9cb5c431cb5fa54e6540a9b40a6f` |
| `95/rdcuehcw.inf` | 7401 | `d2b6379d127166fee7d88d86ee58fbc2ad879a075e39bb8000b573820a5f831a` |
| `95/rdcumsc.sys` | 246912 | `e4e75d2f506ec6b9bd9347cf24088ce946440f5a73500f393ce2ab6310d6ad75` |
| `95/rdcumscw.inf` | 4744 | `1546110187edccb1d12854e98209b1cb6d99278d649ff346e07e3ca5dbebe830` |
| `95/rdcumsio.pdr` | 15251 | `fdf467733bbb11494844a82c2a4d639fe1498eaa4b64e4f3877b06ddc1f2c9dd` |
| `95/rdcumsiw.inf` | 1114 | `b76d91f7986d2296303614b9d679ee608420f10d8072ddc64a208dfebffc1ebb` |
| `95/rdcupg.dll` | 8436 | `55d3fc0d1fd8ec41d2d896ad3bd1c1dfc3ffb65a8d8e9bdc656f4d99358aebb6` |
| `95/rdcuusbd.sys` | 7168 | `08bbe7e2af8980a2228cf95b51b38d8f546f15b10ee6275cba98aae88b1020ea` |
| `95/rdcuxhci.sys` | 607469 | `46c424e61aff40af962037efae97017d0f1c839acd8322a8b350525f267b1e01` |
| `95/rdcuxhcw.inf` | 26584 | `ed0850b4645da80de9328a1bf1eec70a3818c0dcb72da4516490b1e27acde3a3` |
| `98-me/RDCUMSBT.TXT` | 392 | `c5ec977fa24986db265800ae0c143051cf102a0e4a6217fe7cc72d70d2977ec0` |
| `98-me/cm/RDCUPFW.VXD` | 12353 | `ea239287f498f37a85c78b933c1c45179c0bc61139759196867aa03fd618f375` |
| `98-me/cm/rdcucm.inf` | 17593 | `127db1f1e222cd029886d9b9bb3877f1589a22b3811ca0bcff52958c220c809c` |
| `98-me/cm/rdcucm.sys` | 697899 | `655c1239e27995015e68f4180e09755fc659494be9e06329fa206ffee3e98854` |
| `98-me/cm/tbnet/rdcunet.inf` | 5624 | `f50317e3a955d9d7d03596ebacefd3bad89e2f0c7fe29ac5965229b68dd97666` |
| `98-me/cm/tbnet/rdcunet.sys` | 20364 | `714aeceb43a71d8460d8513d8196f9c19b47dc32a666b8da571ded08f3e19d92` |
| `98-me/fe/rdcuxhci.inf` | 48796 | `754f7c7cb218b9431a47ccdf3abd28f7ac603b3d00f732f03e95b79987ea3ae0` |
| `98-me/rdcuas.inf` | 5968 | `91e0f66532d593816f0adbdffc6ecca5de755300125f7722c64872b39b953f3d` |
| `98-me/rdcuas.sys` | 185344 | `e5648314e32660eca7f2100907911ee678d581105079e23ff984e114728ddb20` |
| `98-me/rdcuasio.inf` | 2089 | `6c07002c83ada279256e8f2feb2c4365c9cbd8706b68bb19efe22a0063b5371b` |
| `98-me/rdcuasio.pdr` | 7849 | `62ee7a0288d2105e3b0dba8468534af0fc21852a331c1f9c131262dd9c3d039f` |
| `98-me/rdcuehci.inf` | 7418 | `c659270ddee274e54cbae4ecaef20c1cb2b8f1854a65869f5bbf95b0908ba4d1` |
| `98-me/rdcuehci.sys` | 239373 | `2f52f01e0fb9c9974d3e18f66c2dac0ac1fe9cb5c431cb5fa54e6540a9b40a6f` |
| `98-me/rdcumsc.inf` | 3899 | `254b264140bb41ab5157f3f7a655f31e2a4c413073cf5bf173ad1030b958aaba` |
| `98-me/rdcumsc.sys` | 246912 | `d6d5c6678d322ceaf4d6cd0aed6182bed80ca28203656711fc16137b3bb48ab3` |
| `98-me/rdcumsio.inf` | 2004 | `5aa22313e1a4ed326408502578ab05dc0d5609c35740d4e9f89a5b1735edd113` |
| `98-me/rdcumsio.pdr` | 15251 | `fdf467733bbb11494844a82c2a4d639fe1498eaa4b64e4f3877b06ddc1f2c9dd` |
| `98-me/rdcuxhci.inf` | 49281 | `a044ebd5984c4cadd7b1c2b25ee1c86e3ff92d958085f913373fdf065dd5cb52` |
| `98-me/rdcuxhci.sys` | 607469 | `46c424e61aff40af962037efae97017d0f1c839acd8322a8b350525f267b1e01` |
| `INSTALL.BAT` | 5104 | `23a5e001f2d96ac02bc7af64c9afb7833d27b8591f1baa026f6d2b1a59ff901e` |
| `INTEGRATE.TXT` | 6487 | `08161639368e8fec2bfd29067bc138f289791e2ae13220be020dc5c6a333e1fc` |
| `LICENSE` | 18431 | `189b1af95d661151e054cea10c91b3d754e4de4d3fecfb074c1fb29476f7167b` |
| `LICENSE-docs.md` | 2752 | `0d80b1bc69363ea26a544b8f0b0d46539b90ffbd50894b098358381ee59968a1` |
| `SETUP.EXE` | 78336 | `b62357977221d5ea06fcd288defacc5c961b4a7e46338444262b1ca7efe6777e` |
| `SHA256.TXT` | 16756 | `524860805a55dba25ff6534e495a403843fb10e992e34a241e21f15f42d31f5e` |
| `USBDRV/audio/95/rdcuau95.inf` | 1085 | `73e6af3f1c392f4ab936fe077fbf37d8193349aff0687c14ea25d69331f53fb3` |
| `USBDRV/audio/95/rdcuaud.sys` | 131136 | `2f379ba66fa6ed695af4543a22b57a3caa8f788d2ebcd20d156daf1eebfc7cda` |
| `USBDRV/audio/98-me/rdcuaud.inf` | 11763 | `e4acfb71c202fdcbca330970f35ea6e71e93f92b63bdc447f86c2b75e8a4eb9e` |
| `USBDRV/audio/98-me/rdcuaud.sys` | 131136 | `0d1f12509e4671d002423d1fd2a58ce8415aae37f918246feee495cb0cb2687a` |
| `USBDRV/audio/nt-x64/rdcuaud.cat` | 2377 | `016aab552a42963fcb6098edd9ca60fd1f2f63aadf6e035359e88bb995db481f` |
| `USBDRV/audio/nt-x64/rdcuaud.inf` | 11763 | `e4acfb71c202fdcbca330970f35ea6e71e93f92b63bdc447f86c2b75e8a4eb9e` |
| `USBDRV/audio/nt-x64/rdcuaud.sys` | 168520 | `533e7e4d7e7975e79ca97c0374da06ebd08264f9c8e70147972e35411c2deb6c` |
| `USBDRV/audio/nt-x86/rdcuaud.inf` | 11763 | `e4acfb71c202fdcbca330970f35ea6e71e93f92b63bdc447f86c2b75e8a4eb9e` |
| `USBDRV/audio/nt-x86/rdcuaud.sys` | 131136 | `0d1f12509e4671d002423d1fd2a58ce8415aae37f918246feee495cb0cb2687a` |
| `USBDRV/audio/nt3-4/rdcuaud.sys` | 131136 | `2f379ba66fa6ed695af4543a22b57a3caa8f788d2ebcd20d156daf1eebfc7cda` |
| `USBDRV/audio/nt3-4/rdcuauwn.inf` | 1074 | `d850dc45976202a723fa3ba6a5022c225b35a6ca62a1f1fe26951deed3573556` |
| `USBDRV/cdc/nt-x64/rdcucdc.inf` | 9625 | `369854c833548aae94db9ac1294bad82fde5cd5f54eeb43829a723c81ff2e820` |
| `USBDRV/cdc/nt-x86/rdcucdc.inf` | 9625 | `369854c833548aae94db9ac1294bad82fde5cd5f54eeb43829a723c81ff2e820` |
| `USBDRV/cdc/nt-x86/rdcucdcm.inf` | 8450 | `d1a61b747fa66195225c7d9107c4813890b1cd41ad16d3437fccb2dcd494510b` |
| `USBDRV/floppy/98-me/rdcuflp9.inf` | 1332 | `53288df30868ab3d0d944ffbe9adb976f3051200401c99e42271a080b8eec384` |
| `USBDRV/floppy/98-me/rdcuflpm.inf` | 1240 | `85ebd9f7f6dabcf5477720bd9a2ab307fba15df9a1a282abfbdcaaf89822e6d2` |
| `USBDRV/gamepad/98-me/rdcupad.sys` | 27136 | `f17a68ebebc7f3120e4ab0011c9ea75808171d915feb41cf6ac8e5902169f62b` |
| `USBDRV/gamepad/98-me/rdcupad9.inf` | 11079 | `64e2d49e605c4c1bc6f8406a343090664c00a36657d66930f6dd445debb332a1` |
| `USBDRV/gamepad/nt-x64/rdcupad.cat` | 2379 | `381ae6f41bc269b6dcf09452e0d452e72a4a7ffd8c22cc8cb5619216cdfaeb3f` |
| `USBDRV/gamepad/nt-x64/rdcupad.sys` | 36936 | `817c43344da548291dbd64c399e191b1686ef3820abc91874fb52daf03b0c7bf` |
| `USBDRV/gamepad/nt-x64/rdcupadx.inf` | 7889 | `1b52543ad2e8ceabb8e725a0750ed6986ee3ed73815dff8887379881d19b9a6f` |
| `USBDRV/gamepad/nt-x86/rdcupad.sys` | 27136 | `f17a68ebebc7f3120e4ab0011c9ea75808171d915feb41cf6ac8e5902169f62b` |
| `USBDRV/gamepad/nt-x86/rdcupad2.inf` | 11063 | `3d5657c984f066212fdca96dd2b854b048321e630e42d5d40beb241c80401eba` |
| `USBDRV/gamepad/nt-x86/rdcupadx.inf` | 7889 | `1b52543ad2e8ceabb8e725a0750ed6986ee3ed73815dff8887379881d19b9a6f` |
| `USBDRV/hid/95/hidclass.sys` | 56768 | `5faf15ce7eb60c317b11e8115accdf1b3ff0fb1058cde68baee9c8f3dd34c715` |
| `USBDRV/hid/95/rdcuhdu.inf` | 3308 | `ed33a80f1bfa86c35747d3b0413b91fae384b2a93a572483b1dcc6f3b8d59f5a` |
| `USBDRV/hid/95/rdcuhdu.sys` | 54688 | `7aee1d867dcbadc23bda844d07bc5aa825d73f9242a633f700c6cf1dac977263` |
| `USBDRV/hid/nt3-4/hidclass.sys` | 56768 | `5faf15ce7eb60c317b11e8115accdf1b3ff0fb1058cde68baee9c8f3dd34c715` |
| `USBDRV/hid/nt3-4/rdcuhdu.inf` | 3308 | `ed33a80f1bfa86c35747d3b0413b91fae384b2a93a572483b1dcc6f3b8d59f5a` |
| `USBDRV/hid/nt3-4/rdcuhdu.sys` | 54688 | `7aee1d867dcbadc23bda844d07bc5aa825d73f9242a633f700c6cf1dac977263` |
| `USBDRV/midi/95/rdcumd95.inf` | 642 | `1d304d3f1f9a5a4b5dc6b77a02a347466520d503a558bf8ad89bad413e0e491b` |
| `USBDRV/midi/95/rdcumidi.sys` | 56192 | `0b7c0db2346c87f0a9defdcc771b75133f565da0811172077d6057a0c2c250f3` |
| `USBDRV/midi/98-me/rdcumidi.inf` | 5356 | `c5924c1f2b12e08bf9e7bd2afb995263fd5ad9efdc45ce1eb6a1fea8d09ca6b9` |
| `USBDRV/midi/98-me/rdcumidi.sys` | 56192 | `1b1f77c8a084b7f72399949c69810a60f0a20cafa8e911e5ebe1266c31934936` |
| `USBDRV/midi/nt-x64/rdcumidi.cat` | 2381 | `6b7ddeab632d40b57f88fe786502769a078a5b591789d261b318bc2eb142e09c` |
| `USBDRV/midi/nt-x64/rdcumidi.inf` | 5356 | `c5924c1f2b12e08bf9e7bd2afb995263fd5ad9efdc45ce1eb6a1fea8d09ca6b9` |
| `USBDRV/midi/nt-x64/rdcumidi.sys` | 68168 | `1d3db774c2116e1cee7515da3b5aa553be035129d51f4e1ff475340ef0eada61` |
| `USBDRV/midi/nt-x86/rdcumidi.inf` | 5356 | `c5924c1f2b12e08bf9e7bd2afb995263fd5ad9efdc45ce1eb6a1fea8d09ca6b9` |
| `USBDRV/midi/nt-x86/rdcumidi.sys` | 56192 | `1b1f77c8a084b7f72399949c69810a60f0a20cafa8e911e5ebe1266c31934936` |
| `USBDRV/midi/nt3-4/rdcumdwn.inf` | 686 | `78d7af64c518f0ab266ace761be18067ede257150b47ae1908f436ac5b0e5941` |
| `USBDRV/midi/nt3-4/rdcumidi.sys` | 56192 | `0b7c0db2346c87f0a9defdcc771b75133f565da0811172077d6057a0c2c250f3` |
| `USBDRV/network/nt-x64/rdcurnds.inf` | 2873 | `1a9b1a9f4d4ce23da1b7fc0d0f8f9708878e1dac3c38e39c618930f9f9133aea` |
| `USBDRV/network/nt-x86/rdcurnds.inf` | 2873 | `1a9b1a9f4d4ce23da1b7fc0d0f8f9708878e1dac3c38e39c618930f9f9133aea` |
| `USBDRV/printer/95/rdcuprmn.dll` | 28672 | `e6e6739f94c7a28ee49fcc328a4843b71e77c47aa8b5044f095d41355a07608d` |
| `USBDRV/printer/95/rdcuprn.sys` | 46080 | `323518ffd834e67d2dbba0afec2d55e6749dec6e0b3f601617c084cd66b2a1ec` |
| `USBDRV/printer/95/rdcuprnw.inf` | 1348 | `78f304065555f5cc89b62c6f4124444a0eecdd07f4135e77f911a6ccc2d3c10d` |
| `USBDRV/printer/98-me/rdcuprmn.dll` | 28672 | `6696f39b0f9cd203ff19a6305b466339e8084db69d7debec8746f91db420a212` |
| `USBDRV/printer/98-me/rdcuprn.inf` | 2655 | `1026f8242ef888cb6efb4dc0a0311f858a2139c58d52a3723ee336202129330e` |
| `USBDRV/printer/98-me/rdcuprn.sys` | 46080 | `79d292e49e5a8815394449f0a5978ecca8a70a7b548778e4c87d6b37279a43c8` |
| `USBDRV/printer/98-me/rdcuprnm.inf` | 1114 | `aaad37e7febbb61ec8b3da48b3b921cb900a46021be21217af3c3df543add3a6` |
| `USBDRV/printer/nt3-4/rdcuprmn.dll` | 28672 | `e6e6739f94c7a28ee49fcc328a4843b71e77c47aa8b5044f095d41355a07608d` |
| `USBDRV/printer/nt3-4/rdcuprn.sys` | 46080 | `323518ffd834e67d2dbba0afec2d55e6749dec6e0b3f601617c084cd66b2a1ec` |
| `USBDRV/printer/nt3-4/rdcuprnw.inf` | 1348 | `78f304065555f5cc89b62c6f4124444a0eecdd07f4135e77f911a6ccc2d3c10d` |
| `USBDRV/ptp/98-me/rdcuptpm.inf` | 1965 | `9e9e9e17b91bb38f590bdfa40410daeaaed605b6dae7b0d4c513d0bc2fdc7815` |
| `USBDRV/rdc-usb-function-drivers.cer` | 936 | `f1184b06ba9b03804bcb20a1df0a4519831e3a20f03524665face9be7fdd1904` |
| `USBDRV/serial/95/rdcuser.sys` | 74432 | `80caa8776eb046c91c5a1e02da3ad9b01b2e49afb832bc587ef5f36c8990fc21` |
| `USBDRV/serial/95/rdcuserw.inf` | 5225 | `45168ec60a0f519a99101c0c92ce5c87146ba815704b2ab16d4f6343cb13479a` |
| `USBDRV/serial/98-me/rdcuser.sys` | 74432 | `30915d7f9992541c9cc4c4b757916da0da5f4f3c0f94224e34f00bd5770f5bb9` |
| `USBDRV/serial/98-me/rdcuser9.inf` | 11967 | `72bc027ee77426337148ca2a8adac9008288e18d44287b4701e340d254018f16` |
| `USBDRV/serial/nt-x86/rdcuser.sys` | 74432 | `30915d7f9992541c9cc4c4b757916da0da5f4f3c0f94224e34f00bd5770f5bb9` |
| `USBDRV/serial/nt-x86/rdcuser2.inf` | 2644 | `603021d13597b836c305f4b8dd3941f002ad5121d741d58f4cbc115256f0d2d2` |
| `USBDRV/serial/nt3-4/rdcuser.sys` | 74432 | `80caa8776eb046c91c5a1e02da3ad9b01b2e49afb832bc587ef5f36c8990fc21` |
| `USBDRV/serial/nt3-4/rdcuserw.inf` | 5225 | `45168ec60a0f519a99101c0c92ce5c87146ba815704b2ab16d4f6343cb13479a` |
| `USBDRV/storage/98-me/rdcumsc.sys` | 246912 | `d6d5c6678d322ceaf4d6cd0aed6182bed80ca28203656711fc16137b3bb48ab3` |
| `USBDRV/storage/98-me/rdcurtsm.inf` | 2692 | `b4c851076cbc080880d542a3ba17ff8cdfdb325936764b1756d28acaed311d3e` |
| `USBDRV/test/uac1/98-me/README.TXT` | 1330 | `7a6ee9402a5f10010a28c92a88599a5fd7bb9ec3bf2fbb9151b38134553f006c` |
| `USBDRV/test/uac1/98-me/rdcuuac1.inf` | 4085 | `aff981161f7386c3487425c2bb07a8791faefefdb290940f46b48481bd1571c7` |
| `USBDRV/test/uac1/98-me/rdcuuac1.sys` | 68928 | `6ecd0f9d8e8a28b5f3f6795da9af5358f9145dea45166b4ef87d03c105f167ce` |
| `USBDRV/video/98-me/rdcucam.exe` | 28672 | `fbf666ab63c6dd14b323e865017a3f37e963a90eff426b7b7cc908bddc3d2b6d` |
| `USBDRV/video/98-me/rdcuvdu.inf` | 4464 | `0498e52930745204acbe18312c5468b9e1f6cbada13e8950d379ace218e7382c` |
| `USBDRV/video/98-me/rdcuvdu.sys` | 59264 | `5982aa3462f91280891391658a211546777adab4d8da6b327878c7a4b07d4409` |
| `USBDRV/video/nt-x86/rdcucam.exe` | 28672 | `fbf666ab63c6dd14b323e865017a3f37e963a90eff426b7b7cc908bddc3d2b6d` |
| `USBDRV/video/nt-x86/rdcuvdu.inf` | 4464 | `0498e52930745204acbe18312c5468b9e1f6cbada13e8950d379ace218e7382c` |
| `USBDRV/video/nt-x86/rdcuvdu.sys` | 59264 | `5982aa3462f91280891391658a211546777adab4d8da6b327878c7a4b07d4409` |
| `nt-x64/cm/rdcucm.cat` | 2358 | `650e80b1a82dc40382b18cf5269481d35d17fed19b8d018253341f61e1d8aba9` |
| `nt-x64/cm/rdcucm.inf` | 13286 | `7961d3d6baafe168236fec68963ab3b753efc19de3245824c4e9eeba719323f5` |
| `nt-x64/cm/rdcucm.sys` | 722488 | `295aeaf41dc40a97a88114abe5887431a29643a412916993a326f96ac607895c` |
| `nt-x64/cm/rdcucmf.cat` | 2360 | `c0d2512cda4af587a6030162acee79203375736257916b93be826460d32476fa` |
| `nt-x64/cm/rdcucmf.inx` | 10499 | `ec7ca12aa8f7dc12e99cc284f201923382b47b9fa26394a2868a9ec9710499d5` |
| `nt-x64/cm/tbnet/rdcunet.cat` | 2694 | `a839aab84e5d7423a4c35487bcd1c909beaae736db4da90f1b5b907c36f8f5a8` |
| `nt-x64/cm/tbnet/rdcunet.inf` | 3679 | `31b60bf1d11dc7e361b8bbb4637cd67a36c2bbcea3e7740b3b977c329448df30` |
| `nt-x64/cm/tbnet/rdcunet.sys` | 23608 | `acccb5c5a9b593a68ffe8dac278356320bdde7905ec49c53c1c63d2650c6a676` |
| `nt-x64/cm/tbnet/rdcunet6.sys` | 25144 | `fa59812e3ca41b3f6f9ad6b37cdb7bcf790c51291ec94d9b64028ba08a5d989e` |
| `nt-x64/rdcuas.cat` | 2373 | `7f4e17f3a85efd929fb01c312be6d74829a6ca3f33ea67f75e04a84ca7a94e61` |
| `nt-x64/rdcuas.inf` | 5968 | `91e0f66532d593816f0adbdffc6ecca5de755300125f7722c64872b39b953f3d` |
| `nt-x64/rdcuas.sys` | 142408 | `e1a5ecbf719b3cf9ecac8617ad66ed183026b019f6bd325116458ee7edfdcde1` |
| `nt-x64/rdcuflpn.inf` | 1291 | `90eaa561a1773ec69b060865295e565e2cc59994c9779f353b0df019101ed5df` |
| `nt-x64/rdcutest.cer` | 926 | `c7b3709529cb8defea354bed49969bb1df6928ad1e128662eb40e70c262b0fff` |
| `nt-x64/rdcuxhci.cat` | 2366 | `6eccd5ea94b6c68320b7faca8193f3e1ae4fe71b2ba76b4da9e63781a53e2a1d` |
| `nt-x64/rdcuxhci.inf` | 12530 | `405579bf51aa05eb33b9abe722ec19f77fef32dad0bdddd0031e4a514db34146` |
| `nt-x64/rdcuxhci.sys` | 681528 | `0b2a2dea1d054acfc908e9f55e0d4175009134dc54270703d9e7406f8db88037` |
| `nt-x86/cm/RDCUPFW.SYS` | 13564 | `5d1802f5c467c73c37b4c78eccb3beb180d28c11c4f7b8a9d92754984e95400a` |
| `nt-x86/cm/rdcucm.inf` | 17593 | `127db1f1e222cd029886d9b9bb3877f1589a22b3811ca0bcff52958c220c809c` |
| `nt-x86/cm/rdcucm.sys` | 697899 | `655c1239e27995015e68f4180e09755fc659494be9e06329fa206ffee3e98854` |
| `nt-x86/cm/rdcucmf.inx` | 11569 | `c432d2b5a9e136be31d07918ba2288d6a2a3f7233efa9a38f3e21cb51de549f3` |
| `nt-x86/cm/rdcuhlpr.sys` | 6912 | `c05bb0b4964334bd15b3208de919f0d60e5b5cca6ac27d04a8cbdf8f01a2ccd8` |
| `nt-x86/cm/tbnet/rdcunet.inf` | 5624 | `f50317e3a955d9d7d03596ebacefd3bad89e2f0c7fe29ac5965229b68dd97666` |
| `nt-x86/cm/tbnet/rdcunet.sys` | 20364 | `714aeceb43a71d8460d8513d8196f9c19b47dc32a666b8da571ded08f3e19d92` |
| `nt-x86/cm/tbnet/rdcunet6.sys` | 18432 | `5e10c7386d0af4b3c4fb309b04ddb7509adc3f6b8f69af66041af5531d745ec8` |
| `nt-x86/rdcuas.inf` | 5968 | `91e0f66532d593816f0adbdffc6ecca5de755300125f7722c64872b39b953f3d` |
| `nt-x86/rdcuas.sys` | 185344 | `e5648314e32660eca7f2100907911ee678d581105079e23ff984e114728ddb20` |
| `nt-x86/rdcuehci.inf` | 7418 | `c659270ddee274e54cbae4ecaef20c1cb2b8f1854a65869f5bbf95b0908ba4d1` |
| `nt-x86/rdcuehci.sys` | 239373 | `2f52f01e0fb9c9974d3e18f66c2dac0ac1fe9cb5c431cb5fa54e6540a9b40a6f` |
| `nt-x86/rdcuflpn.inf` | 1291 | `90eaa561a1773ec69b060865295e565e2cc59994c9779f353b0df019101ed5df` |
| `nt-x86/rdcuhlpr.sys` | 6912 | `c05bb0b4964334bd15b3208de919f0d60e5b5cca6ac27d04a8cbdf8f01a2ccd8` |
| `nt-x86/rdcuxhci.inf` | 49281 | `a044ebd5984c4cadd7b1c2b25ee1c86e3ff92d958085f913373fdf065dd5cb52` |
| `nt-x86/rdcuxhci.sys` | 607469 | `46c424e61aff40af962037efae97017d0f1c839acd8322a8b350525f267b1e01` |
| `nt3-4/cm/rdcucm.sys` | 697899 | `655c1239e27995015e68f4180e09755fc659494be9e06329fa206ffee3e98854` |
| `nt3-4/cm/rdcucmf.inx` | 11569 | `c432d2b5a9e136be31d07918ba2288d6a2a3f7233efa9a38f3e21cb51de549f3` |
| `nt3-4/cm/rdcucmw.inf` | 9812 | `7d4134c83395fedb27bff00f4eb269e855e9d136daffe4ec67bbb4e99541b4ca` |
| `nt3-4/cm/tbnet/rdcunet.sys` | 20364 | `714aeceb43a71d8460d8513d8196f9c19b47dc32a666b8da571ded08f3e19d92` |
| `nt3-4/cm/tbnet/rdcunetw.inf` | 1158 | `82d8093289215db680c008622b7990d9a8a0ef186f239dcb450c8095c217a370` |
| `nt3-4/rdcuehci.sys` | 239373 | `2f52f01e0fb9c9974d3e18f66c2dac0ac1fe9cb5c431cb5fa54e6540a9b40a6f` |
| `nt3-4/rdcuehcw.inf` | 7401 | `d2b6379d127166fee7d88d86ee58fbc2ad879a075e39bb8000b573820a5f831a` |
| `nt3-4/rdcumsc.sys` | 246912 | `e4e75d2f506ec6b9bd9347cf24088ce946440f5a73500f393ce2ab6310d6ad75` |
| `nt3-4/rdcumscw.inf` | 4744 | `1546110187edccb1d12854e98209b1cb6d99278d649ff346e07e3ca5dbebe830` |
| `nt3-4/rdcuusbd.sys` | 7168 | `08bbe7e2af8980a2228cf95b51b38d8f546f15b10ee6275cba98aae88b1020ea` |
| `nt3-4/rdcuxhci.sys` | 607469 | `46c424e61aff40af962037efae97017d0f1c839acd8322a8b350525f267b1e01` |
| `nt3-4/rdcuxhcw.inf` | 26584 | `ed0850b4645da80de9328a1bf1eec70a3818c0dcb72da4516490b1e27acde3a3` |
| `otherpkgs.txt` | 8153 | `2882cbb238ba2110a0407d261a59b2385951a9be88c844b08565187e91446584` |
| `readme.txt` | 24578 | `6fba10289059ea9c354251ed45b8f0fb993f91e804dd5eab8b7b0daa2a2681a5` |
| `tools/rdcuinst/RDCUDI.EXE` | 19516 | `22faaa4828aeb1b43957666f73c2779924cf3c40086c993c63720f3e8dd30552` |
| `tools/rdcuinst/RDCUFIN.EXE` | 663552 | `a1839e2ef52c0a95a8e15cabbee35a788f19b9cc41f1ae3860fc6c9756520957` |
| `tools/rdcuinst/RDCUFN64.EXE` | 1023488 | `0708644a41a22643b3169fe19e8c0008601d50f0ca71a3e6779f532c153f3105` |
| `tools/rdcuinst/RDCUIN64.EXE` | 1762816 | `c1acb76988ce03b4d22d38bb586b0e949e87b19613d893d4ac9c4bcdb1700dcc` |
| `tools/rdcuinst/RDCUINST.EXE` | 1118208 | `753847e3d7eb190d0f534aefd691108f64343328dd9363fa0069ab91610b3d7f` |
| `tools/rdcuinst/RDCUSC64.EXE` | 1731072 | `dd5b9112095f212ee1853c7114ed5ceea953a5176b71d590111e9ba562181ae6` |
| `tools/rdcuinst/RDCUSCR.EXE` | 1096704 | `18cc1f62f9426209eef8589c0807db34347c7243c2dbe43fc7bdcf31c1e2dcb5` |
| `tools/rdcuinst/RDCUWIZ.EXE` | 1236992 | `58283a9d3c0a6ac321549bfb9d5b5227c7de83f837f9562adad4b85c74d1a420` |
| `tools/rdcuinst/RDCUWZ31.EXE` | 1239040 | `5523362c8fdb073d165ebb3a47992b24c697db8f9f8537a2ee0f1f301da4ec7d` |
| `tools/rdcuinst/RDCUWZ64.EXE` | 1903104 | `9e1a431208b24fd225d83ed7d99db4346246cb470ec2ec740d517f041cc3efe0` |
| `tools/rdcuinst/README.TXT` | 48908 | `e2aa631de796cfd0e707c64f9d6547f7e547d97334dd148b2fd6cbaeda15df02` |
| `tools/rdcumark/RDCUMARK.EXE` | 188416 | `0793ad17dbf9ac35f0a0bd14c3febec8f788059d134da45b4e3532e08ba4eeab` |
| `tools/rdcumark/RDCUMK64.EXE` | 216576 | `20ef94ea636b740385d17de8079e065aa8c7bfbb802eba1cf861fc2185a4a589` |
| `tools/rdcumark/README.TXT` | 4609 | `88af6632957108941890b8e4fb89ed287a105f9d45aae0fc85e85c63bcb7ddc9` |
| `tools/rdcuqual/QUALREP.BAT` | 3017 | `8494302d3c1076805ea84cdc2302e50826c3627eebdeb9c21753a8da2133bf32` |
| `tools/rdcuqual/RDCUQUAL.EXE` | 178494 | `968aef5e77ede4f94afdb7ad11d511ae3a68aefe4642ce3408fb46a797b5393d` |
| `tools/rdcuqual/RDCUQUAL.TXT` | 41197 | `75cf085439f754989f1b4191630e7b1346f7212a736253046e02d3aa322bc71f` |
| `tools/rdcutree/RDCUTR31.EXE` | 780800 | `f53521a084169b24a46ad7f67cef298ba630a51c9b61de4f41492047f66c9394` |
| `tools/rdcutree/RDCUTR32.EXE` | 790528 | `c01518e7b7715a189fe7fa106e4b218d3e59fd5dd8a6c7bb770eca55851ac485` |
| `tools/rdcutree/RDCUTR64.EXE` | 1063936 | `02bc6afee7395ff479c43b0aff26d3b1daefe3887b70dc915fd33cc7aa51a9c7` |
| `tools/rdcutree/README.TXT` | 38266 | `d7f8740131fcfae71dc213d677919ed49e851f5a39d195f075ad5f95e42268f2` |

## Release 0.1.7.0

[releases/0.1.7.0/](0.1.7.0/) holds the exact files from the base download.

- Release source (rdc-usb-windows) is commit `68809ac192d7f340d9d5bd011fdef81fe1c7e35b`.
- Release scope is `noboot`.
- rdc-usb-core (xHCI) is pinned at `e2e4f52fcf99290d12f3ad2d38a35b806e154bd8`.
- rdc-usb-core (EHCI) is pinned at `e2e4f52fcf99290d12f3ad2d38a35b806e154bd8`.
- rdc-usb-function-drivers is pinned at `254e12b4c4fc02e01679e9c5b9c1a8b47d0e1e67`.

Gates passed on the signed download (SHA-256 `6699286970bfd72fdb74e604d097e97c54f25083e44cd76862e2bbb4c525804a`), except the upgrade legs 98se-upg, 98se-uas, xp-upg, 7x64-uas (owed by maintainer exception, rig defect; see the install legs record).

Install legs of the download: [docs/testing/release-install-0.1.7.0.md](../docs/testing/release-install-0.1.7.0.md).

Windows x64 signing certificate thumbprint `72631CD4C2BBFE8D2B9DC2128ED4F7147C363C55`.

| Download | Bytes | SHA-256 |
|---|---:|---|
| `rdc-usb-windows-0.1.7.0.zip` | 13818967 | `6699286970bfd72fdb74e604d097e97c54f25083e44cd76862e2bbb4c525804a` |

Compared with snapshot 0.1.6.0: 14 unchanged, 0 added, 0 removed, 167 changed.

| Path | Bytes | SHA-256 |
|---|---:|---|
| `95/RDCUPFW.VXD` | 12353 | `75b9e3b034e29649fd995fe71bd35f6bb5875a4334dd4757048705e522c146ba` |
| `95/cm/rdcucm.sys` | 698107 | `b3930e4f243b09de2a510ded2a53a6e4cfd0741ee4addd45e7c42b03adc0fb3b` |
| `95/cm/rdcucmw.inf` | 9812 | `8441c391bc3ccce83aff966a8afa1e7567694efadc39e7613974a65f2286bdd1` |
| `95/cm/tbnet/rdcunet.sys` | 20764 | `024607866fcf9abd65e5f852f348b44fdfe2f4e1ea495430bf5670f5811d15d6` |
| `95/cm/tbnet/rdcunetw.inf` | 1158 | `0646d89d29d20bf772e9f6e71561a1bdee9243018965b7978420239296d72bcf` |
| `95/rdcuehci.sys` | 239373 | `778a3b644cdafd2b6adf2a5265a149886dcf8470c8c72cec1b74cbf60fed6892` |
| `95/rdcuehcw.inf` | 7401 | `4a960496a43fc857195dd43e0c93c75e4ca62849a9533ee671afe6a64d5b2abc` |
| `95/rdcumsc.sys` | 246944 | `26a6c6fbf76fa4ed9b961c53a93dfa6e1af9d234b31a987ff8dcf7274baa1cfd` |
| `95/rdcumscw.inf` | 4744 | `3cfebff79c407cb197c26d90d18a3759311039f34ebf668a35ff6a0db0408fe3` |
| `95/rdcumsio.pdr` | 15251 | `3d0d72feaafbfe85d165e11fb5f3652824408f27455a52ac8e27c82a1e77357f` |
| `95/rdcumsiw.inf` | 1114 | `a43789f12446451f1c37e19b69f48d99c855351856c592e1c107f7930589ced6` |
| `95/rdcupg.dll` | 8436 | `55d3fc0d1fd8ec41d2d896ad3bd1c1dfc3ffb65a8d8e9bdc656f4d99358aebb6` |
| `95/rdcuusbd.sys` | 7168 | `fc0a44d87b5b4839463dd614a5056858caf9e290dc118ac8adf9975345478408` |
| `95/rdcuxhci.sys` | 608973 | `77fc75a3377a328b16c848cb4d70f25d3af3e77b71a6be15da61c53cffdaab84` |
| `95/rdcuxhcw.inf` | 26584 | `e79ca8926ba465292d715b4f2be40f81df768de8060785007b139288e3b2aee6` |
| `98-me/RDCUMSBT.TXT` | 392 | `7c77961a898c1d7e57c843a86260e1a6189eb7cbc61912b56b3a17e269565f59` |
| `98-me/cm/RDCUPFW.VXD` | 12353 | `75b9e3b034e29649fd995fe71bd35f6bb5875a4334dd4757048705e522c146ba` |
| `98-me/cm/rdcucm.inf` | 17593 | `dbc1af85a70354f6636f282f74e926f7e722a7259fdc5e23cba66efe1f650743` |
| `98-me/cm/rdcucm.sys` | 698107 | `b3930e4f243b09de2a510ded2a53a6e4cfd0741ee4addd45e7c42b03adc0fb3b` |
| `98-me/cm/tbnet/rdcunet.inf` | 5624 | `a025b45c0726283a985bddfc01b6b51bd7a9329c3763df2d252535c8d58b7000` |
| `98-me/cm/tbnet/rdcunet.sys` | 20764 | `024607866fcf9abd65e5f852f348b44fdfe2f4e1ea495430bf5670f5811d15d6` |
| `98-me/fe/rdcuxhci.inf` | 48796 | `71465814256a85ffa201cfa3210a088e5b042b0e4d62bef949ab8500492f9a02` |
| `98-me/rdcuas.inf` | 5968 | `73c0cbfcd3871809aff2a186f8e5bae78da8807bfc9bf3dedb1eec84db8a4ad0` |
| `98-me/rdcuas.sys` | 185376 | `f3860ed14f6e0c056ccfcbf2d10745137e38a602109921fd0f984b09d6b28e59` |
| `98-me/rdcuasio.inf` | 2089 | `81fba512836512967b7ecf53277faf93b1c499662854d484956dd0d66d94f231` |
| `98-me/rdcuasio.pdr` | 7849 | `3ea149ee2ce286c7f7d811740599685cd53c227160bb35d3c0dfc9e66d98a01e` |
| `98-me/rdcuehci.inf` | 7418 | `81a3abf44bb9c74d84ef9252727643b3abe774868f71865ba2f9538d06b5bb4f` |
| `98-me/rdcuehci.sys` | 239373 | `778a3b644cdafd2b6adf2a5265a149886dcf8470c8c72cec1b74cbf60fed6892` |
| `98-me/rdcumsc.inf` | 3899 | `2196861420dae322208214ad5b99f85e9a8ad6abd13327f1cf5886b62d84e5db` |
| `98-me/rdcumsc.sys` | 246944 | `7093fd7459f8c15c82fb03412bc4b8c2f64c421110708a879bb1f79367e43842` |
| `98-me/rdcumsio.inf` | 2004 | `56b30af2477a29002fdf16aade772270fde7b20d959817a3b496cef1da5d609e` |
| `98-me/rdcumsio.pdr` | 15251 | `3d0d72feaafbfe85d165e11fb5f3652824408f27455a52ac8e27c82a1e77357f` |
| `98-me/rdcuxhci.inf` | 49281 | `bc4a629c5f959f1ea38fe7d076c8f48b5cf2b2be9da24f6fe8d2b96d35bdc3e5` |
| `98-me/rdcuxhci.sys` | 608973 | `77fc75a3377a328b16c848cb4d70f25d3af3e77b71a6be15da61c53cffdaab84` |
| `INSTALL.BAT` | 5104 | `23a5e001f2d96ac02bc7af64c9afb7833d27b8591f1baa026f6d2b1a59ff901e` |
| `INTEGRATE.TXT` | 6487 | `08161639368e8fec2bfd29067bc138f289791e2ae13220be020dc5c6a333e1fc` |
| `LICENSE` | 18431 | `189b1af95d661151e054cea10c91b3d754e4de4d3fecfb074c1fb29476f7167b` |
| `LICENSE-docs.md` | 2752 | `0d80b1bc69363ea26a544b8f0b0d46539b90ffbd50894b098358381ee59968a1` |
| `SETUP.EXE` | 78336 | `4442999b883cd69ff67399dc9ed07b72c6221d6a3afce70079eb3a44526494e7` |
| `SHA256.TXT` | 16756 | `a51a000e19564cfd3c4c283ae1acc6f28a3b9587c81b57f9289a6aa7ac7f71d2` |
| `USBDRV/audio/95/rdcuau95.inf` | 1085 | `0d6e84d904ee9505304b5d60655ff1e8575c941ba0356adaba2d2cda66afa73c` |
| `USBDRV/audio/95/rdcuaud.sys` | 131168 | `d9dc80cfbdbafe83475e73211595883e7340f8e30a21133bdb643f5ba3112bbb` |
| `USBDRV/audio/98-me/rdcuaud.inf` | 11763 | `8cb175cdfe4702c1aa5c57984dc5f4473b237e2a19fd32fa15c2b734492f055e` |
| `USBDRV/audio/98-me/rdcuaud.sys` | 131168 | `c1fd20972760b2f03aa4cec872f2742bf06d981c8638bbc4fd4c83c446f3aacc` |
| `USBDRV/audio/nt-x64/rdcuaud.cat` | 2377 | `a806899d8620353c65ad697baa79ea3e65603a86b02eaeaf9f092729dad53c13` |
| `USBDRV/audio/nt-x64/rdcuaud.inf` | 11763 | `8cb175cdfe4702c1aa5c57984dc5f4473b237e2a19fd32fa15c2b734492f055e` |
| `USBDRV/audio/nt-x64/rdcuaud.sys` | 169032 | `507c44d155abbeeb46b281998ec3c617eaaab0017e2ebf6771cc5dcb5facd2bd` |
| `USBDRV/audio/nt-x86/rdcuaud.inf` | 11763 | `8cb175cdfe4702c1aa5c57984dc5f4473b237e2a19fd32fa15c2b734492f055e` |
| `USBDRV/audio/nt-x86/rdcuaud.sys` | 131168 | `c1fd20972760b2f03aa4cec872f2742bf06d981c8638bbc4fd4c83c446f3aacc` |
| `USBDRV/audio/nt3-4/rdcuaud.sys` | 131168 | `d9dc80cfbdbafe83475e73211595883e7340f8e30a21133bdb643f5ba3112bbb` |
| `USBDRV/audio/nt3-4/rdcuauwn.inf` | 1074 | `2d99ceb5295f3fe25ee45a9806fce1b7a7f60bcedce1a6294b8f4aa4624a8038` |
| `USBDRV/cdc/nt-x64/rdcucdc.inf` | 9625 | `08133ad4904353ff3045ee29e7a39124c7fb767c3a9fa79c691e3502c7efe92a` |
| `USBDRV/cdc/nt-x86/rdcucdc.inf` | 9625 | `08133ad4904353ff3045ee29e7a39124c7fb767c3a9fa79c691e3502c7efe92a` |
| `USBDRV/cdc/nt-x86/rdcucdcm.inf` | 8450 | `c2e7b67a45fcd001504bdcc7d22ac65f252a95aefad3fd345c995a448c8d910b` |
| `USBDRV/floppy/98-me/rdcuflp9.inf` | 1332 | `5215c6509eb983dd633feafb3daaafca25003b63899deabd79740450a1ffe0e1` |
| `USBDRV/floppy/98-me/rdcuflpm.inf` | 1240 | `e1b380dd481f36e6e64063ba0bb525887c647d51a04f94ca7adf151f68bc7f0e` |
| `USBDRV/gamepad/98-me/rdcupad.sys` | 27136 | `c375b994e0b6a048254fefdc257717a0b8ee72879bc9ce27e99f86e887cf232e` |
| `USBDRV/gamepad/98-me/rdcupad9.inf` | 11079 | `c7e6e7d88b6ba29e7de270c21aacdc05560200b192178140d7b7a0389a90e028` |
| `USBDRV/gamepad/nt-x64/rdcupad.cat` | 2379 | `0f7427d28f7afb1abfec70e8e2037209455b59e71c02830794bb85e7f89b232b` |
| `USBDRV/gamepad/nt-x64/rdcupad.sys` | 36936 | `b7d01b207ba1c599cdf4335609dad05456f8d318dddfca08bf228d2c26974f8a` |
| `USBDRV/gamepad/nt-x64/rdcupadx.inf` | 7889 | `8f85e552841a99ee2b0de532e23ca3a437125d71e33f254ba67d44122bf4fe90` |
| `USBDRV/gamepad/nt-x86/rdcupad.sys` | 27136 | `c375b994e0b6a048254fefdc257717a0b8ee72879bc9ce27e99f86e887cf232e` |
| `USBDRV/gamepad/nt-x86/rdcupad2.inf` | 11063 | `a9de62c13e88aaebf5427488780f33798f17f929de5fe6cc5b9c79bc54c7abbc` |
| `USBDRV/gamepad/nt-x86/rdcupadx.inf` | 7889 | `8f85e552841a99ee2b0de532e23ca3a437125d71e33f254ba67d44122bf4fe90` |
| `USBDRV/hid/95/hidclass.sys` | 56768 | `eb5e292f31a073513d50dbcb3f6982ecc262bc444e65e4f47511a3ab0b31992b` |
| `USBDRV/hid/95/rdcuhdu.inf` | 3308 | `4d982b5e7b33edbce212d43ef870304436f8b7ec6bff006702e7266875f72053` |
| `USBDRV/hid/95/rdcuhdu.sys` | 55008 | `7c2416e16d09788b85aea7658b3bbda64ba0a2aaa94a4807f2a2b98d755c4490` |
| `USBDRV/hid/nt3-4/hidclass.sys` | 56768 | `eb5e292f31a073513d50dbcb3f6982ecc262bc444e65e4f47511a3ab0b31992b` |
| `USBDRV/hid/nt3-4/rdcuhdu.inf` | 3308 | `4d982b5e7b33edbce212d43ef870304436f8b7ec6bff006702e7266875f72053` |
| `USBDRV/hid/nt3-4/rdcuhdu.sys` | 55008 | `7c2416e16d09788b85aea7658b3bbda64ba0a2aaa94a4807f2a2b98d755c4490` |
| `USBDRV/midi/95/rdcumd95.inf` | 642 | `92b73007d6ff92516f0dd7330fbacad02fed1b4e0adabd5669c1ced84f93de21` |
| `USBDRV/midi/95/rdcumidi.sys` | 56224 | `778b4ec1e51ffc5ce4a9e900229446a6edb1648b32554070979f06283325fac8` |
| `USBDRV/midi/98-me/rdcumidi.inf` | 5356 | `444d723aedb288d1a3a21fe484f94171bc16319d35f139f7f51ea4024bc65177` |
| `USBDRV/midi/98-me/rdcumidi.sys` | 56224 | `2492896e4a0b27fd0e74e901be1f54581e58d150747f9ab6a5fa27e944390369` |
| `USBDRV/midi/nt-x64/rdcumidi.cat` | 2381 | `6630992c0c337a20d43c7beb1e177e804d4bf4275ea5520c1fe11557670827c6` |
| `USBDRV/midi/nt-x64/rdcumidi.inf` | 5356 | `444d723aedb288d1a3a21fe484f94171bc16319d35f139f7f51ea4024bc65177` |
| `USBDRV/midi/nt-x64/rdcumidi.sys` | 68168 | `f190b298d6f7c44d6ca5a5b5bd395795aee538be6272e052bc7bee6d3f736373` |
| `USBDRV/midi/nt-x86/rdcumidi.inf` | 5356 | `444d723aedb288d1a3a21fe484f94171bc16319d35f139f7f51ea4024bc65177` |
| `USBDRV/midi/nt-x86/rdcumidi.sys` | 56224 | `2492896e4a0b27fd0e74e901be1f54581e58d150747f9ab6a5fa27e944390369` |
| `USBDRV/midi/nt3-4/rdcumdwn.inf` | 686 | `7e606f38de9752b7a688af1917bb8bbb03d6744d9300202a1b559f035239d1f9` |
| `USBDRV/midi/nt3-4/rdcumidi.sys` | 56224 | `778b4ec1e51ffc5ce4a9e900229446a6edb1648b32554070979f06283325fac8` |
| `USBDRV/network/nt-x64/rdcurnds.inf` | 2873 | `37248bf9c67fadd2ac9639acf547f464eda771092faef83eddc150062a02db1c` |
| `USBDRV/network/nt-x86/rdcurnds.inf` | 2873 | `37248bf9c67fadd2ac9639acf547f464eda771092faef83eddc150062a02db1c` |
| `USBDRV/printer/95/rdcuprmn.dll` | 28672 | `86d1472a3422971edacb7e4f7110ed28f31fa869b0c94cd1d4646188f8a9fc1d` |
| `USBDRV/printer/95/rdcuprn.sys` | 46112 | `deecbd650f63b6693f5dac13fad43d6dc8502ffeaac96b87454b71d6f9ff84f2` |
| `USBDRV/printer/95/rdcuprnw.inf` | 1348 | `a5e9dc1e7d8fc37c6044e3c06a1cb2bf1d5ba8e40a281a462ff3555dd3002e29` |
| `USBDRV/printer/98-me/rdcuprmn.dll` | 28672 | `97b55fe6b64d4014772c60f094eb10923c70f816249a8a1e407ddc78b6e0a789` |
| `USBDRV/printer/98-me/rdcuprn.inf` | 2655 | `41cc8258bba2d5a998aea79ee9e4a45dd8d1f3311f156d00dd0a5122930bc754` |
| `USBDRV/printer/98-me/rdcuprn.sys` | 46112 | `1bc4867e37bd92c7fa2286d8792aa48bebb860a48c1bd6cc103002bbaaedc94e` |
| `USBDRV/printer/98-me/rdcuprnm.inf` | 1114 | `772e4ce635a9341be2ed6c9b8d441e480e6a54d07d0f1d314d2544635818b50f` |
| `USBDRV/printer/nt3-4/rdcuprmn.dll` | 28672 | `86d1472a3422971edacb7e4f7110ed28f31fa869b0c94cd1d4646188f8a9fc1d` |
| `USBDRV/printer/nt3-4/rdcuprn.sys` | 46112 | `deecbd650f63b6693f5dac13fad43d6dc8502ffeaac96b87454b71d6f9ff84f2` |
| `USBDRV/printer/nt3-4/rdcuprnw.inf` | 1348 | `a5e9dc1e7d8fc37c6044e3c06a1cb2bf1d5ba8e40a281a462ff3555dd3002e29` |
| `USBDRV/ptp/98-me/rdcuptpm.inf` | 1965 | `de9763860048a94a223be08fd40e4542e5e95b25e0b2e953761b704c79872650` |
| `USBDRV/rdc-usb-function-drivers.cer` | 936 | `f1184b06ba9b03804bcb20a1df0a4519831e3a20f03524665face9be7fdd1904` |
| `USBDRV/serial/95/rdcuser.sys` | 74464 | `ddcf7d28fdf6d9aa3018314f45e28b8d933da2d499472e0c8893a7866161f104` |
| `USBDRV/serial/95/rdcuserw.inf` | 5225 | `4f4bf47a864a5d3c3a063a0dbd75baeea6ec3003137a93f66a5f1acad7642d0d` |
| `USBDRV/serial/98-me/rdcuser.sys` | 74464 | `edf4cb31dc3c2cc6ab00d2dbd0171d9126d6424d8e84a0753db30eb771380278` |
| `USBDRV/serial/98-me/rdcuser9.inf` | 11967 | `b9ecb6c85ef180196aeecdb0c91a4012357082778eccc27d84794e8bd6a6f1c1` |
| `USBDRV/serial/nt-x86/rdcuser.sys` | 74464 | `edf4cb31dc3c2cc6ab00d2dbd0171d9126d6424d8e84a0753db30eb771380278` |
| `USBDRV/serial/nt-x86/rdcuser2.inf` | 2644 | `65b7fe1535bd16ce0d675d0027881b02ff7a0c4284e395e5425cc8bff72d7298` |
| `USBDRV/serial/nt3-4/rdcuser.sys` | 74464 | `ddcf7d28fdf6d9aa3018314f45e28b8d933da2d499472e0c8893a7866161f104` |
| `USBDRV/serial/nt3-4/rdcuserw.inf` | 5225 | `4f4bf47a864a5d3c3a063a0dbd75baeea6ec3003137a93f66a5f1acad7642d0d` |
| `USBDRV/storage/98-me/rdcumsc.sys` | 246944 | `7093fd7459f8c15c82fb03412bc4b8c2f64c421110708a879bb1f79367e43842` |
| `USBDRV/storage/98-me/rdcurtsm.inf` | 2692 | `ed1a51c611b4342dee417ea54c6983dc7224a4313eabd5dfb4f098639c572f15` |
| `USBDRV/test/uac1/98-me/README.TXT` | 1330 | `7a6ee9402a5f10010a28c92a88599a5fd7bb9ec3bf2fbb9151b38134553f006c` |
| `USBDRV/test/uac1/98-me/rdcuuac1.inf` | 4085 | `1035436d8d905349bbfe3cf8ad62f755155e8de957ce64a7f4ee0ccec70b0caa` |
| `USBDRV/test/uac1/98-me/rdcuuac1.sys` | 68928 | `15a94110e4de4a3d4fba8dd1418995aeb48bbe5f136720fd09f37ce4ab7294ef` |
| `USBDRV/video/98-me/rdcucam.exe` | 28672 | `d84477e0fd8e98f5b601216ad49439a19192a169d8c85d82f8268cf1b3e6817d` |
| `USBDRV/video/98-me/rdcuvdu.inf` | 4464 | `869cedfee54e4134cd6c2a39fc7fb47b0fa681f7825c705b68f885a373f28dac` |
| `USBDRV/video/98-me/rdcuvdu.sys` | 59712 | `8170b8ff7730a1859b3cc29a2aabc33777d0a93177ddb4111b66dea1fa17a21b` |
| `USBDRV/video/nt-x86/rdcucam.exe` | 28672 | `d84477e0fd8e98f5b601216ad49439a19192a169d8c85d82f8268cf1b3e6817d` |
| `USBDRV/video/nt-x86/rdcuvdu.inf` | 4464 | `869cedfee54e4134cd6c2a39fc7fb47b0fa681f7825c705b68f885a373f28dac` |
| `USBDRV/video/nt-x86/rdcuvdu.sys` | 59712 | `8170b8ff7730a1859b3cc29a2aabc33777d0a93177ddb4111b66dea1fa17a21b` |
| `nt-x64/cm/rdcucm.cat` | 2358 | `6cbed447122f8bcc8b79a24bdf0f2e93bcdfa9b07fc443b6e516075d9ca0b3d9` |
| `nt-x64/cm/rdcucm.inf` | 13286 | `3f3520275d5952ab8c07835dff59aa4f2a691ab81ba9ab05a06ee10ae76b46e1` |
| `nt-x64/cm/rdcucm.sys` | 722488 | `d74acd965acafaaa79736db5bc13b40aa062f6c17176c4758f8a330741cd469d` |
| `nt-x64/cm/rdcucmf.cat` | 2360 | `fd4f3dfb358116ff200608e8b91ecdbf9a1482ccc590903a0204601342b5dbf6` |
| `nt-x64/cm/rdcucmf.inx` | 10499 | `b7ddea944cfa913e449c1c4fb963aabe18b57b74da0e4e51b0552fdeafdc77e7` |
| `nt-x64/cm/tbnet/rdcunet.cat` | 2694 | `0768dc37cf904880b2ce111450ff065b6caba2615ef54af01a2e1b4f00d18edb` |
| `nt-x64/cm/tbnet/rdcunet.inf` | 3679 | `d1bc0d07b3d91e482294c615e7d5af6a7ed5b73572610fdb0769b81ed303e589` |
| `nt-x64/cm/tbnet/rdcunet.sys` | 24120 | `f310e9933a656e98cf2e37ab0b7c8ab88be4da92cb20767addf0ce9234160f82` |
| `nt-x64/cm/tbnet/rdcunet6.sys` | 25144 | `338a96b9c6c1f6fe3d43ec15ce9b762cd5843129aa159e70515df1c891863334` |
| `nt-x64/rdcuas.cat` | 2373 | `6e09a762c84d8a3a66e1c65841026a3b6b72d236be0b3434a9bb425df73d121e` |
| `nt-x64/rdcuas.inf` | 5968 | `73c0cbfcd3871809aff2a186f8e5bae78da8807bfc9bf3dedb1eec84db8a4ad0` |
| `nt-x64/rdcuas.sys` | 142408 | `bb4b54d7a4a522cbf2ff6384d5e69e300f6f3af77ebfb389edfc3241e7300e94` |
| `nt-x64/rdcuflpn.inf` | 1291 | `2f67ee501462aef8267edb38a490268b640bbc24437ccb18d5bccb37ed8ce3ee` |
| `nt-x64/rdcutest.cer` | 926 | `c7b3709529cb8defea354bed49969bb1df6928ad1e128662eb40e70c262b0fff` |
| `nt-x64/rdcuxhci.cat` | 2366 | `a7585dc2604d745218b5919aeadff109475a27bb9d202fcc44f291dd8dd5e511` |
| `nt-x64/rdcuxhci.inf` | 12530 | `e94d989ef04103989f1403f01635aa8bfae69956faf89643151e7548d6c0d390` |
| `nt-x64/rdcuxhci.sys` | 683576 | `ab3a29b71c2b2abf280190bf9e996cb78013eab27058a01508f461af0e53613c` |
| `nt-x86/cm/RDCUPFW.SYS` | 13564 | `cb8ce78de11aaaee2d5461e383008546b4f2b9273e08f9aec43310b86f4228d9` |
| `nt-x86/cm/rdcucm.inf` | 17593 | `dbc1af85a70354f6636f282f74e926f7e722a7259fdc5e23cba66efe1f650743` |
| `nt-x86/cm/rdcucm.sys` | 698107 | `b3930e4f243b09de2a510ded2a53a6e4cfd0741ee4addd45e7c42b03adc0fb3b` |
| `nt-x86/cm/rdcucmf.inx` | 11569 | `75489d679838763ece163e558896963336e39fb574202d24cbd621e318a6ff69` |
| `nt-x86/cm/rdcuhlpr.sys` | 6912 | `9c831991aa01b78cd090c05ff9aa5459577e6163e1b52b9e4534c575faf6012b` |
| `nt-x86/cm/tbnet/rdcunet.inf` | 5624 | `a025b45c0726283a985bddfc01b6b51bd7a9329c3763df2d252535c8d58b7000` |
| `nt-x86/cm/tbnet/rdcunet.sys` | 20764 | `024607866fcf9abd65e5f852f348b44fdfe2f4e1ea495430bf5670f5811d15d6` |
| `nt-x86/cm/tbnet/rdcunet6.sys` | 18432 | `821f983bcb0eb19cc1733dea2a0193af2dcebd825a61fed02e003faea0704083` |
| `nt-x86/rdcuas.inf` | 5968 | `73c0cbfcd3871809aff2a186f8e5bae78da8807bfc9bf3dedb1eec84db8a4ad0` |
| `nt-x86/rdcuas.sys` | 185376 | `f3860ed14f6e0c056ccfcbf2d10745137e38a602109921fd0f984b09d6b28e59` |
| `nt-x86/rdcuehci.inf` | 7418 | `81a3abf44bb9c74d84ef9252727643b3abe774868f71865ba2f9538d06b5bb4f` |
| `nt-x86/rdcuehci.sys` | 239373 | `778a3b644cdafd2b6adf2a5265a149886dcf8470c8c72cec1b74cbf60fed6892` |
| `nt-x86/rdcuflpn.inf` | 1291 | `2f67ee501462aef8267edb38a490268b640bbc24437ccb18d5bccb37ed8ce3ee` |
| `nt-x86/rdcuhlpr.sys` | 6912 | `9c831991aa01b78cd090c05ff9aa5459577e6163e1b52b9e4534c575faf6012b` |
| `nt-x86/rdcuxhci.inf` | 49281 | `bc4a629c5f959f1ea38fe7d076c8f48b5cf2b2be9da24f6fe8d2b96d35bdc3e5` |
| `nt-x86/rdcuxhci.sys` | 608973 | `77fc75a3377a328b16c848cb4d70f25d3af3e77b71a6be15da61c53cffdaab84` |
| `nt3-4/cm/rdcucm.sys` | 698107 | `b3930e4f243b09de2a510ded2a53a6e4cfd0741ee4addd45e7c42b03adc0fb3b` |
| `nt3-4/cm/rdcucmf.inx` | 11569 | `75489d679838763ece163e558896963336e39fb574202d24cbd621e318a6ff69` |
| `nt3-4/cm/rdcucmw.inf` | 9812 | `8441c391bc3ccce83aff966a8afa1e7567694efadc39e7613974a65f2286bdd1` |
| `nt3-4/cm/tbnet/rdcunet.sys` | 20764 | `024607866fcf9abd65e5f852f348b44fdfe2f4e1ea495430bf5670f5811d15d6` |
| `nt3-4/cm/tbnet/rdcunetw.inf` | 1158 | `0646d89d29d20bf772e9f6e71561a1bdee9243018965b7978420239296d72bcf` |
| `nt3-4/rdcuehci.sys` | 239373 | `778a3b644cdafd2b6adf2a5265a149886dcf8470c8c72cec1b74cbf60fed6892` |
| `nt3-4/rdcuehcw.inf` | 7401 | `4a960496a43fc857195dd43e0c93c75e4ca62849a9533ee671afe6a64d5b2abc` |
| `nt3-4/rdcumsc.sys` | 246944 | `26a6c6fbf76fa4ed9b961c53a93dfa6e1af9d234b31a987ff8dcf7274baa1cfd` |
| `nt3-4/rdcumscw.inf` | 4744 | `3cfebff79c407cb197c26d90d18a3759311039f34ebf668a35ff6a0db0408fe3` |
| `nt3-4/rdcuusbd.sys` | 7168 | `fc0a44d87b5b4839463dd614a5056858caf9e290dc118ac8adf9975345478408` |
| `nt3-4/rdcuxhci.sys` | 608973 | `77fc75a3377a328b16c848cb4d70f25d3af3e77b71a6be15da61c53cffdaab84` |
| `nt3-4/rdcuxhcw.inf` | 26584 | `e79ca8926ba465292d715b4f2be40f81df768de8060785007b139288e3b2aee6` |
| `otherpkgs.txt` | 8153 | `2882cbb238ba2110a0407d261a59b2385951a9be88c844b08565187e91446584` |
| `readme.txt` | 23928 | `99ffd6726cd4b0e1fbfeb4d25f54058b0561612ed1efe2137740af9551ba15b3` |
| `tools/rdcuinst/RDCUDI.EXE` | 19516 | `539668e3960706966f5374a324e3de3bfe46dfc319511c0e6afca78d1f57eb08` |
| `tools/rdcuinst/RDCUFIN.EXE` | 663552 | `c7f326e8d9fa2281299fef7a30bf22f012a106969adfb85fd4592490fca75482` |
| `tools/rdcuinst/RDCUFN64.EXE` | 1024000 | `fcb0c4c77af0fd8cfddd0ac5d52d34b26d1657165171f752e5520bdba5f84436` |
| `tools/rdcuinst/RDCUIN64.EXE` | 1762816 | `2c7f2ea7ea713846a929728a1bf0006daf2668c8d5c2d4f13c1a982a56ee34de` |
| `tools/rdcuinst/RDCUINST.EXE` | 1118208 | `5270b60d2bad7d81d3313536759f20ebdc6d310d5ea19f23949599a41cdd2da7` |
| `tools/rdcuinst/RDCUSC64.EXE` | 1731584 | `229cde625fb7bc1f47ae29c99a5284e0d7c2548f597d8058cabd4f5fdf4aebf2` |
| `tools/rdcuinst/RDCUSCR.EXE` | 1097216 | `c4ab8c444ebace4365a3914f840eceab526054bd95e1724657a5617ea42520d2` |
| `tools/rdcuinst/RDCUWIZ.EXE` | 1236992 | `701524dab66249cd106f1be0d353fd46a295f808801749423a4da78fc954c1ec` |
| `tools/rdcuinst/RDCUWZ31.EXE` | 1239040 | `1f539892fad34c88b4d92eb204c19f2f1873129107e025b7bea235a73cdff7db` |
| `tools/rdcuinst/RDCUWZ64.EXE` | 1903104 | `5a0e5e29c914602ef5423846cd928ba446e0344d2a35a0e1f8297534145229a8` |
| `tools/rdcuinst/README.TXT` | 48908 | `e2aa631de796cfd0e707c64f9d6547f7e547d97334dd148b2fd6cbaeda15df02` |
| `tools/rdcumark/RDCUMARK.EXE` | 188416 | `43107b5cf88fe7857d61127a06dca2f5a58ccabf75528dbe2abc933ded0f1c79` |
| `tools/rdcumark/RDCUMK64.EXE` | 217088 | `50f884fe908c081e8488a9083ff7792aa39f0b60c8043d64af0736967cb98417` |
| `tools/rdcumark/README.TXT` | 4609 | `88af6632957108941890b8e4fb89ed287a105f9d45aae0fc85e85c63bcb7ddc9` |
| `tools/rdcuqual/QUALREP.BAT` | 3017 | `8494302d3c1076805ea84cdc2302e50826c3627eebdeb9c21753a8da2133bf32` |
| `tools/rdcuqual/RDCUQUAL.EXE` | 178494 | `732d3bfb53d2439bd20d97c12470f42b115f0758e614cb6405f8087e8db677c0` |
| `tools/rdcuqual/RDCUQUAL.TXT` | 41197 | `75cf085439f754989f1b4191630e7b1346f7212a736253046e02d3aa322bc71f` |
| `tools/rdcutree/RDCUTR31.EXE` | 781312 | `0e4e6b6041ddadd5d6ef70297b25fdd13a06963473a54fa3fa1d5f2fde971450` |
| `tools/rdcutree/RDCUTR32.EXE` | 790528 | `a5b916bd6eeacb2114ee1dde101a707435f7593f44caa5d731ad0abaf5a06d70` |
| `tools/rdcutree/RDCUTR64.EXE` | 1063936 | `714ff5638231a8fdd1c2edf8925b0d39cc2a9b6e2c672b4abda494396a9c5b72` |
| `tools/rdcutree/README.TXT` | 38266 | `d7f8740131fcfae71dc213d677919ed49e851f5a39d195f075ad5f95e42268f2` |

## Release 0.1.8.0

[releases/0.1.8.0/](0.1.8.0/) holds the exact files from the base download.

- Release source (rdc-usb-windows) is commit `476da313b1a55e86b848e7c7d7bb656d24a57c83`.
- Release scope is `noboot`.
- rdc-usb-core (xHCI) is pinned at `e2e4f52fcf99290d12f3ad2d38a35b806e154bd8`.
- rdc-usb-core (EHCI) is pinned at `9c407d0c776d7a483cfdfa2f4e32b4aed5f8dd01`.
- rdc-usb-function-drivers is pinned at `ee353977ac38a9a28b91a466197c6fcef884eeb7`.

Gates passed on the signed download (SHA-256 `1ab5ce67aada0b2b74ea2c28550264906cc9b8c1b1ef38674fc6f2731f2340d1`), except the upgrade legs 98se-upg (the known gap of issue 0100) and xp-upg (Setup exit 4 over a hand-bound MIDI package, issue 0102) and the stress legs 98se-load (gate verdict FAIL in its last run: the guest froze after the forced pull, issue 0002; earlier runs INCOMPLETE at the Bulk-Only step, issue 0103) and 98se-load-clean (INCOMPLETE at the Bulk-Only step, issue 0103), which the maintainers approved recording as owed (the approval covered the release with those four legs owed; the 98 SE upgrade installer behaviour is unchanged since 0.1.7.0, the others were rig defects when it was given). The four were read again on the signed download after the rig faults were fixed, and the install legs 2000sp4-uas and xp-x64-uas then passed; see the install legs record. The guest legs ran on the first signed cut of this release (SHA-256 `bdeb9fc5f0b2947be04d2093e2061e6495c5f08f2663e7d602b56ad8e3b7ef6d`); the download was cut again only to add the Windows 98 first edition networking limit to the readme, and every file differs from the first cut only in PE link timestamps, checksums, debug-directory timestamps and the new x64 signatures (the same certificate), plus readme.txt and SHA256.TXT as a result. The install legs me and me-uas met known issue 0002 (Windows Me stops responding after a disk is unplugged during a write; listed in the known limits) (not run again, by maintainer decision).

Install legs of the download: [docs/testing/release-install-0.1.8.0.md](../docs/testing/release-install-0.1.8.0.md).

Windows x64 signing certificate thumbprint `72631CD4C2BBFE8D2B9DC2128ED4F7147C363C55`.

| Download | Bytes | SHA-256 |
|---|---:|---|
| `rdc-usb-windows-0.1.8.0.zip` | 14042518 | `1ab5ce67aada0b2b74ea2c28550264906cc9b8c1b1ef38674fc6f2731f2340d1` |

Compared with snapshot 0.1.7.0: 11 unchanged, 5 added, 3 removed, 167 changed.

| Path | Bytes | SHA-256 |
|---|---:|---|
| `95/RDCUPFW.VXD` | 12957 | `624acce9573b90d8de8195bc7695f449044a9a67936d4788517cdef1d3706fa5` |
| `95/cm/rdcucm.sys` | 705323 | `dfea5a24cf5aa710d221ff605aaa11b207b17ca1c72468d8b9686733fd665b51` |
| `95/cm/rdcucmw.inf` | 9812 | `357f274bfe61dd2ec2a035465d391624d78e6b63ef10e7b1d0d4f1d3498a7295` |
| `95/cm/tbnet/rdcun95.inf` | 1221 | `f98f5332e939eb3fb943d43067d178dae02515f24e7838a2aaafea2fd23d42e3` |
| `95/cm/tbnet/rdcun95.sys` | 16896 | `7039885db5e0a53a11af0d41fa28fbb22dad8764be6d183b16b9f8d0625763a3` |
| `95/rdcuehci.sys` | 255245 | `641caf7356028765e718b151cb7f10c1ee55d24d3dcdb594a546db75d172d982` |
| `95/rdcuehcw.inf` | 7620 | `4e7a9bc8ad383400f9f7f9ab9c3c856f8ca4a5cf84029b1f0beedf96fd900925` |
| `95/rdcumsc.sys` | 250816 | `82590354d3c8aca95e6a6839bdf1a7f16544e9974b50a89d9c9be1f8c6afdabf` |
| `95/rdcumscw.inf` | 4744 | `adb975bc9efb9dfe0d5bc313baacc9cd863a1cb30ebfb1e1ca07e1d3e5ac080f` |
| `95/rdcumsio.pdr` | 15251 | `9a24bf93548b24fb0e1640da1101ceed81c7ff5b01894a05e3db3e61f918d8f6` |
| `95/rdcumsiw.inf` | 1114 | `9cff2ea1a7d49c03519b6fe9bfb691df158b23f64de8db44a9c8ba3352c29cdb` |
| `95/rdcupg.dll` | 8436 | `55d3fc0d1fd8ec41d2d896ad3bd1c1dfc3ffb65a8d8e9bdc656f4d99358aebb6` |
| `95/rdcuusbd.sys` | 7168 | `e9162b2771d8eb68841a8a1ad09413331afbe78cd3eba24add6178ed3e8521e2` |
| `95/rdcuxhci.sys` | 615005 | `de5207dd7ab6a01c62c3161494e2f5b668e3a611458b4187ee8299a8d3f64f0a` |
| `95/rdcuxhcw.inf` | 26584 | `f58db3c9bc9ed19e9e1cc411aabf9b5665fe8b3b6bc492571d5665a6ef63e4d8` |
| `98-me/RDCUMSBT.TXT` | 392 | `f365d610fd5a15c2a1b289681142bff677e86a6b2288afce306ec697329939b4` |
| `98-me/cm/RDCUPFW.VXD` | 12957 | `624acce9573b90d8de8195bc7695f449044a9a67936d4788517cdef1d3706fa5` |
| `98-me/cm/rdcucm.inf` | 17593 | `1ba3742fda059d722fe2848810cb828a74710364196b3a9668b48ce8a9b4be83` |
| `98-me/cm/rdcucm.sys` | 705323 | `dfea5a24cf5aa710d221ff605aaa11b207b17ca1c72468d8b9686733fd665b51` |
| `98-me/cm/tbnet/rdcunet.inf` | 5624 | `44201029ff7224d68c320106ab509ac58e152a9bec8b4c3edbd57716a5f271c4` |
| `98-me/cm/tbnet/rdcunet.sys` | 23148 | `b9a6c4f57874202a72696a7c7fefdb746cd9645be20092ffb45e4c9b62078342` |
| `98-me/fe/rdcuxhci.inf` | 48796 | `8f9a382015364d3b2455367bd5be14c2762929c4558ef4345918e9bdfa89351b` |
| `98-me/rdcuas.inf` | 5968 | `0295ca444c783ceab3a2954f63a987594dcc607f1d732e325d597780d71a8091` |
| `98-me/rdcuas.sys` | 193088 | `a7f42aad678036946ed87a4836ffa0d7260da983bb571f5b6c4c8de4446d6961` |
| `98-me/rdcuasio.inf` | 2089 | `8257eae1e821f9fd47522e331fb10a698f1aadc277b38c553ebc55886a98bf34` |
| `98-me/rdcuasio.pdr` | 7849 | `6f312fcf186703351c460a171fbfb1967cd652456f5232b2c0c9472506f55b88` |
| `98-me/rdcuehci.inf` | 7527 | `590f0602b80bf4d7ebde20c0e494bb6f2acfe498763c1482bcd761f2ae6fe1bd` |
| `98-me/rdcuehci.sys` | 255245 | `641caf7356028765e718b151cb7f10c1ee55d24d3dcdb594a546db75d172d982` |
| `98-me/rdcumsc.inf` | 3899 | `40288e183280a36a272da93aac3dac75ce1e2611ade5e4c4fe03ecfff95f3d75` |
| `98-me/rdcumsc.sys` | 250816 | `7951168eb78ea708970947aefe7b118b250e59026a31a901ba8effbf6c19c6fa` |
| `98-me/rdcumsio.inf` | 2004 | `54636c823360e6bf163765981f6d8e484e4985d49f5829068cf566b2ab422b25` |
| `98-me/rdcumsio.pdr` | 15251 | `9a24bf93548b24fb0e1640da1101ceed81c7ff5b01894a05e3db3e61f918d8f6` |
| `98-me/rdcuxhci.inf` | 49281 | `29c894273b900cdf118be1f2f095fa3462e8d12e837b3adbb78d05ed6573baa4` |
| `98-me/rdcuxhci.sys` | 615005 | `de5207dd7ab6a01c62c3161494e2f5b668e3a611458b4187ee8299a8d3f64f0a` |
| `INSTALL.BAT` | 5104 | `23a5e001f2d96ac02bc7af64c9afb7833d27b8591f1baa026f6d2b1a59ff901e` |
| `INTEGRATE.TXT` | 6405 | `26c495e9a1db12be44a82ddc0369971cf01869cba849fae1d5772073536d1210` |
| `LICENSE` | 18431 | `189b1af95d661151e054cea10c91b3d754e4de4d3fecfb074c1fb29476f7167b` |
| `LICENSE-docs.md` | 2752 | `0d80b1bc69363ea26a544b8f0b0d46539b90ffbd50894b098358381ee59968a1` |
| `SETUP.EXE` | 78336 | `b345f883156fe96bfe7416dc5927e4e29486108375af87eca58328628378d09b` |
| `SHA256.TXT` | 16954 | `c2bd5ad4a4429139d3f71ba63d530456bf7bfc2d9d8b379d0be5f7e6423d5aef` |
| `USBDRV/audio/95/rdcuau95.inf` | 1085 | `fd71e9575ea7f13126fae345943889153e12b7c3cd6d4a410c60a6a4f435168f` |
| `USBDRV/audio/95/rdcuaud.sys` | 131264 | `5ef3565446319abedfe8038b41d97ac43ae0854431aa419bfc3042cbdfc9e101` |
| `USBDRV/audio/98-me/rdcuaud.inf` | 11763 | `362b89308fbaebf31c4b653081110e2f7830d0140f13dd2de4f6f6431c4b4bce` |
| `USBDRV/audio/98-me/rdcuaud.sys` | 131264 | `45d9d3f6df5c9f40a04918a46f443dcbf659beb5f38dbb29864550b284277c4d` |
| `USBDRV/audio/nt-x64/rdcuaud.cat` | 2377 | `3db09bc018ce9e4f490c8139c47fe63b1b31eacd563fdfb5bd14c383f90db07c` |
| `USBDRV/audio/nt-x64/rdcuaud.inf` | 11763 | `362b89308fbaebf31c4b653081110e2f7830d0140f13dd2de4f6f6431c4b4bce` |
| `USBDRV/audio/nt-x64/rdcuaud.sys` | 169032 | `c7f296ba0ee3dc67d28982c6a4d487c60e3dac1b172600cf5cdb2ddbf82d28ca` |
| `USBDRV/audio/nt-x86/rdcuaud.inf` | 11763 | `362b89308fbaebf31c4b653081110e2f7830d0140f13dd2de4f6f6431c4b4bce` |
| `USBDRV/audio/nt-x86/rdcuaud.sys` | 131264 | `45d9d3f6df5c9f40a04918a46f443dcbf659beb5f38dbb29864550b284277c4d` |
| `USBDRV/audio/nt3-4/rdcuaud.sys` | 131264 | `5ef3565446319abedfe8038b41d97ac43ae0854431aa419bfc3042cbdfc9e101` |
| `USBDRV/audio/nt3-4/rdcuauwn.inf` | 1074 | `8a8177b90c725836f4144b5734f519c23af4cea161ababace598404fba6b2620` |
| `USBDRV/cdc/nt-x64/rdcucdc.inf` | 9625 | `63d62166ed589b69860dfb98a12ee3f075243723371008e37421cc816a4f9e5a` |
| `USBDRV/cdc/nt-x86/rdcucdc.inf` | 9625 | `63d62166ed589b69860dfb98a12ee3f075243723371008e37421cc816a4f9e5a` |
| `USBDRV/cdc/nt-x86/rdcucdcm.inf` | 8450 | `66108688c05f4406245926c7e87da10a9cde693d574b8d86545688f26ffff753` |
| `USBDRV/floppy/98-me/rdcuflp9.inf` | 1332 | `41168d59ccfbd0f88998e56b6901daf5a2054837029786c92860cf9bd1cd0e6f` |
| `USBDRV/floppy/98-me/rdcuflpm.inf` | 1240 | `5b0e68980e4423b7fd4e953dee055e86ea137c7675922eb53b50bb10cb0d5026` |
| `USBDRV/gamepad/98-me/rdcupad.sys` | 27136 | `6c6b8814e3a33314a9f4222dd9580f26e13aafbd90270a1dd9a03b695bdcd867` |
| `USBDRV/gamepad/98-me/rdcupad9.inf` | 11079 | `ff52a57336df390b5d46ca555f319ea5c833a7539a05a21fc17fae2e086f6cad` |
| `USBDRV/gamepad/nt-x64/rdcupad.cat` | 2379 | `577dee4878c27b4aa3271d33f6c2926cd2ac4a878977556b3a88eec45e872b88` |
| `USBDRV/gamepad/nt-x64/rdcupad.sys` | 36936 | `d7806cad97e06a8d12d8c68ea155b8e0f520d01051b380935e34706459aa8c80` |
| `USBDRV/gamepad/nt-x64/rdcupadx.inf` | 7889 | `1cfb9fa87b505d01d5bd011e550f883b78285006c7649a1890e7bf58cbbca278` |
| `USBDRV/gamepad/nt-x86/rdcupad.sys` | 27136 | `6c6b8814e3a33314a9f4222dd9580f26e13aafbd90270a1dd9a03b695bdcd867` |
| `USBDRV/gamepad/nt-x86/rdcupad2.inf` | 11063 | `5cebca6a729908e5108466cc75a6045f5939aa88514b2a1e8aeceb0a6dac6d8c` |
| `USBDRV/gamepad/nt-x86/rdcupadx.inf` | 7889 | `1cfb9fa87b505d01d5bd011e550f883b78285006c7649a1890e7bf58cbbca278` |
| `USBDRV/hid/95/hidclass.sys` | 56768 | `4ab1435fbb00eb9a8e18d6b5dcd0cd19ce9984533deedb323895b5a307548133` |
| `USBDRV/hid/95/rdcuhdu.inf` | 3308 | `396589f1a688a6b8b65725a759c687646b449fa41d843b536398c9115a4463fd` |
| `USBDRV/hid/95/rdcuhdu.sys` | 55104 | `4f1fbabd2de318b970a2b4e2dea64bfe8d3f1420be8c2521cbc59d9b82324cb0` |
| `USBDRV/hid/nt3-4/hidclass.sys` | 56768 | `4ab1435fbb00eb9a8e18d6b5dcd0cd19ce9984533deedb323895b5a307548133` |
| `USBDRV/hid/nt3-4/rdcuhdu.inf` | 3308 | `396589f1a688a6b8b65725a759c687646b449fa41d843b536398c9115a4463fd` |
| `USBDRV/hid/nt3-4/rdcuhdu.sys` | 55104 | `4f1fbabd2de318b970a2b4e2dea64bfe8d3f1420be8c2521cbc59d9b82324cb0` |
| `USBDRV/midi/95/rdcumd95.inf` | 642 | `927efb4bec0b79a7c712aab9ade58aa937e5509f9df44504357a0cc93457f2fc` |
| `USBDRV/midi/95/rdcumidi.sys` | 56352 | `e808685faa1b94625e08cbea165223f622bf566a4c3a02102d7dd4f742cb6335` |
| `USBDRV/midi/98-me/rdcumidi.inf` | 5356 | `90c9aed27943e71fce55d9c8ebe0b169fb0e1077004745436a77660901e4d79f` |
| `USBDRV/midi/98-me/rdcumidi.sys` | 56352 | `2c5b52441a5f258a1a279406459d2d18dd7a4b6dcd505db597ddfbca9a2f1d8c` |
| `USBDRV/midi/nt-x64/rdcumidi.cat` | 2381 | `370dc7ce37b42dcb699b485308b15fd062ef43c13fd430f6b2a81887c3a6d9fa` |
| `USBDRV/midi/nt-x64/rdcumidi.inf` | 5356 | `90c9aed27943e71fce55d9c8ebe0b169fb0e1077004745436a77660901e4d79f` |
| `USBDRV/midi/nt-x64/rdcumidi.sys` | 68168 | `9631ed4087b87d2b200bc9d00a984df26068023c1a1e2446f3bcc30a87c6b451` |
| `USBDRV/midi/nt-x86/rdcumidi.inf` | 5356 | `90c9aed27943e71fce55d9c8ebe0b169fb0e1077004745436a77660901e4d79f` |
| `USBDRV/midi/nt-x86/rdcumidi.sys` | 56352 | `2c5b52441a5f258a1a279406459d2d18dd7a4b6dcd505db597ddfbca9a2f1d8c` |
| `USBDRV/midi/nt3-4/rdcumdwn.inf` | 686 | `4ac49b124c11f5c4fa92843eee96f7f98e62ecdbfc543fc45675f59c8120da3a` |
| `USBDRV/midi/nt3-4/rdcumidi.sys` | 56352 | `e808685faa1b94625e08cbea165223f622bf566a4c3a02102d7dd4f742cb6335` |
| `USBDRV/network/nt-x64/rdcurnds.inf` | 2873 | `552cc3c500bb9b5c5dd877454baf8a9d7b09d4311b7a9b6b7cecae470b43305a` |
| `USBDRV/network/nt-x86/rdcurnds.inf` | 2873 | `552cc3c500bb9b5c5dd877454baf8a9d7b09d4311b7a9b6b7cecae470b43305a` |
| `USBDRV/printer/95/rdcuprmn.dll` | 28672 | `3a64b8ed55e8e0f85e10aae09c2615a2ae2ff3ed310c87d15bd96919adce4132` |
| `USBDRV/printer/95/rdcuprn.sys` | 46240 | `df87d8010fe3c7652e70b31b11dd7e19ec6168676e6f9d88516c9b9f5b23125a` |
| `USBDRV/printer/95/rdcuprnw.inf` | 1348 | `7fc15eba5afbc799d65f17033168525ffdeae9657eab98536ef98a2dbbca162c` |
| `USBDRV/printer/98-me/rdcuprmn.dll` | 28672 | `89ecf20d1aab622844a6c0b7cbf5251b677e20617e19f3e2d12e1c7c325f7d7a` |
| `USBDRV/printer/98-me/rdcuprn.inf` | 2655 | `64811345a5f636190a570865f3059bfe5584db90e802b219d840451804475051` |
| `USBDRV/printer/98-me/rdcuprn.sys` | 46240 | `f999ce32ad1b9ccbe4e31f356459e575d8c8288993b06465eb1b299c36ab0ada` |
| `USBDRV/printer/98-me/rdcuprnm.inf` | 1114 | `39cd5f6764452ee94ce6f157ce384dab499002ee109ba38e11957a8398acb8bc` |
| `USBDRV/printer/nt3-4/rdcuprmn.dll` | 28672 | `3a64b8ed55e8e0f85e10aae09c2615a2ae2ff3ed310c87d15bd96919adce4132` |
| `USBDRV/printer/nt3-4/rdcuprn.sys` | 46240 | `df87d8010fe3c7652e70b31b11dd7e19ec6168676e6f9d88516c9b9f5b23125a` |
| `USBDRV/printer/nt3-4/rdcuprnw.inf` | 1348 | `7fc15eba5afbc799d65f17033168525ffdeae9657eab98536ef98a2dbbca162c` |
| `USBDRV/ptp/98-me/rdcuptpm.inf` | 1965 | `ceda8537c0b61305bf530a80ab4589e3fdf50cfdee59a40ca0c2a8d2f9555c9a` |
| `USBDRV/rdc-usb-function-drivers.cer` | 936 | `f1184b06ba9b03804bcb20a1df0a4519831e3a20f03524665face9be7fdd1904` |
| `USBDRV/serial/95/rdcuser.sys` | 74560 | `d53b87d28b31095d3b379b26ea929594b05436233cb582e98739995f95d58dff` |
| `USBDRV/serial/95/rdcuserw.inf` | 5225 | `436b5d98ccc5c5fd21f18f3ca96341e127e8c06d7940c32314f3401fc89a909c` |
| `USBDRV/serial/98-me/rdcuser.sys` | 74560 | `11b1c062005ede9ca7b06d1a76b29f7250223d6bdc4ec9cccf354dced207b2d8` |
| `USBDRV/serial/98-me/rdcuser9.inf` | 11967 | `be452387abd43c3b7146c00a6e19a2f0a6ec32c455665de75c302f4ce85491a8` |
| `USBDRV/serial/nt-x86/rdcuser.sys` | 74560 | `11b1c062005ede9ca7b06d1a76b29f7250223d6bdc4ec9cccf354dced207b2d8` |
| `USBDRV/serial/nt-x86/rdcuser2.inf` | 2644 | `ff0f70ae7a2fe36980a84ab78930acf14364abb2347627d28e01a25f41783886` |
| `USBDRV/serial/nt3-4/rdcuser.sys` | 74560 | `d53b87d28b31095d3b379b26ea929594b05436233cb582e98739995f95d58dff` |
| `USBDRV/serial/nt3-4/rdcuserw.inf` | 5225 | `436b5d98ccc5c5fd21f18f3ca96341e127e8c06d7940c32314f3401fc89a909c` |
| `USBDRV/storage/98-me/rdcumsc.sys` | 250816 | `7951168eb78ea708970947aefe7b118b250e59026a31a901ba8effbf6c19c6fa` |
| `USBDRV/storage/98-me/rdcurtsm.inf` | 2692 | `1631c8e0b8a1fb0554b1c3a593d77b79ec68b03430875ceae9e08898b4cee2c1` |
| `USBDRV/test/uac1/98-me/README.TXT` | 1330 | `7a6ee9402a5f10010a28c92a88599a5fd7bb9ec3bf2fbb9151b38134553f006c` |
| `USBDRV/test/uac1/98-me/rdcuuac1.inf` | 4085 | `14567101828610367983bc00d5cce651b7f2239a02cbde73f4bf079c907544ce` |
| `USBDRV/test/uac1/98-me/rdcuuac1.sys` | 68928 | `70b12d4ee3be37e4b6c99f11d6359ef29603c6fbcd55c70359b781289712e34e` |
| `USBDRV/video/98-me/rdcucam.exe` | 28672 | `73a19346fd705e45853f7e41f298b5ec7d36b8a695e13540c1283e6968467172` |
| `USBDRV/video/98-me/rdcuvdu.inf` | 4464 | `853b9958e75c133d183cbae41da459a9348825061ed558bc3521db4209d45964` |
| `USBDRV/video/98-me/rdcuvdu.sys` | 59808 | `3f3cafe9608e85c857e1e1611973d012fd73a70375aedf86a677319df38ab2d8` |
| `USBDRV/video/nt-x86/rdcucam.exe` | 28672 | `73a19346fd705e45853f7e41f298b5ec7d36b8a695e13540c1283e6968467172` |
| `USBDRV/video/nt-x86/rdcuvdu.inf` | 4464 | `853b9958e75c133d183cbae41da459a9348825061ed558bc3521db4209d45964` |
| `USBDRV/video/nt-x86/rdcuvdu.sys` | 59808 | `3f3cafe9608e85c857e1e1611973d012fd73a70375aedf86a677319df38ab2d8` |
| `nt-x64/cm/rdcucm.cat` | 2358 | `f8cf84d92aaeeaba83a8257db686e8bc26b74e4b10f4003b28e222e0de6684a0` |
| `nt-x64/cm/rdcucm.inf` | 13286 | `c5d774c126f0aab4cb041b69e14c645c183e5a3247e69cb60ece45b4f74d1178` |
| `nt-x64/cm/rdcucm.sys` | 727096 | `dca72894e57059ad57d2c5c561f7d9eb6874fe089cc314dbb3575655139a0d8b` |
| `nt-x64/cm/rdcucmf.cat` | 2360 | `4bddd5d1c580aaacf9c79ec0bf27f4d008fd9a95675a60f683cae3d45105870e` |
| `nt-x64/cm/rdcucmf.inx` | 10499 | `f54f53ff37d6b769f47f08c6b0eb1574ae2fff17e13d9affe8ea4e12abe1bb8f` |
| `nt-x64/cm/tbnet/rdcunet.cat` | 2694 | `60df781e3147a378173f9dfe2f11c0690d4697fe73bc38ed56c34cb806f43880` |
| `nt-x64/cm/tbnet/rdcunet.inf` | 3679 | `b00f473d7b611386b563440c96228736f2cccb7d3e255cc3911021d5ab030e86` |
| `nt-x64/cm/tbnet/rdcunet.sys` | 25144 | `b8f9320e03a6d71807a294e3bf02a29371900cef8ce0f25b84f8f81b7a7aad6b` |
| `nt-x64/cm/tbnet/rdcunet6.sys` | 25144 | `66e6f4fcce0307822e932b2288ea1a94acd87f1e16a98123d380ca598bc5e4c3` |
| `nt-x64/rdcuas.cat` | 2373 | `2fe749828c4f9ceb877f08c3c63fac82b85991422ddf39e91b71204faf6d3a73` |
| `nt-x64/rdcuas.inf` | 5968 | `0295ca444c783ceab3a2954f63a987594dcc607f1d732e325d597780d71a8091` |
| `nt-x64/rdcuas.sys` | 142920 | `ed59f1a86c5e256ccaf52230cbbd55fc3fd72532057107cfb49c40620f2b726c` |
| `nt-x64/rdcuflpn.inf` | 1291 | `d2689b0b7a5742ddc384c7baf97b89f29235c80aa709e36b077c723f038c03a4` |
| `nt-x64/rdcutest.cer` | 926 | `c7b3709529cb8defea354bed49969bb1df6928ad1e128662eb40e70c262b0fff` |
| `nt-x64/rdcuxhci.cat` | 2366 | `e9e0b8636057b5ff9df51ddd792615a1f9d22ba6247cadc48110efbe7f16138d` |
| `nt-x64/rdcuxhci.inf` | 12530 | `677158928571b30bded9b04c45b29822d12e57011a0c08b9a36eac9b8f110a29` |
| `nt-x64/rdcuxhci.sys` | 691768 | `01484242d9ee319b8eb59ee077aa9565eaee0847b3739e30ad211fa0297fe148` |
| `nt-x86/cm/RDCUPFW.SYS` | 13564 | `14f917034479e41740c7e012c0d608e96f01f8b9c7de8af5847a42bfe65ad97c` |
| `nt-x86/cm/rdcucm.inf` | 17593 | `1ba3742fda059d722fe2848810cb828a74710364196b3a9668b48ce8a9b4be83` |
| `nt-x86/cm/rdcucm.sys` | 705323 | `dfea5a24cf5aa710d221ff605aaa11b207b17ca1c72468d8b9686733fd665b51` |
| `nt-x86/cm/rdcucmf.inx` | 11569 | `dcb87f3513c062996a75d81cb281a3576c39a2d324652472c39988ddb4e20890` |
| `nt-x86/cm/rdcuhlpr.sys` | 6912 | `c6bb12af2db8a71307ea1c4232f9f688d495916d3ca384071f818a4ede7c01db` |
| `nt-x86/cm/tbnet/rdcunet.inf` | 5624 | `44201029ff7224d68c320106ab509ac58e152a9bec8b4c3edbd57716a5f271c4` |
| `nt-x86/cm/tbnet/rdcunet.sys` | 23148 | `b9a6c4f57874202a72696a7c7fefdb746cd9645be20092ffb45e4c9b62078342` |
| `nt-x86/cm/tbnet/rdcunet6.sys` | 18432 | `a48c9620943712e14db185cbe1ee9b33e96ab6cbcfeff77d8f92ed49a786e46a` |
| `nt-x86/rdcuas.inf` | 5968 | `0295ca444c783ceab3a2954f63a987594dcc607f1d732e325d597780d71a8091` |
| `nt-x86/rdcuas.sys` | 193088 | `a7f42aad678036946ed87a4836ffa0d7260da983bb571f5b6c4c8de4446d6961` |
| `nt-x86/rdcuehci.inf` | 7527 | `590f0602b80bf4d7ebde20c0e494bb6f2acfe498763c1482bcd761f2ae6fe1bd` |
| `nt-x86/rdcuehci.sys` | 255245 | `641caf7356028765e718b151cb7f10c1ee55d24d3dcdb594a546db75d172d982` |
| `nt-x86/rdcuflpn.inf` | 1291 | `d2689b0b7a5742ddc384c7baf97b89f29235c80aa709e36b077c723f038c03a4` |
| `nt-x86/rdcuhlpr.sys` | 6912 | `c6bb12af2db8a71307ea1c4232f9f688d495916d3ca384071f818a4ede7c01db` |
| `nt-x86/rdcuxhci.inf` | 49281 | `29c894273b900cdf118be1f2f095fa3462e8d12e837b3adbb78d05ed6573baa4` |
| `nt-x86/rdcuxhci.sys` | 615005 | `de5207dd7ab6a01c62c3161494e2f5b668e3a611458b4187ee8299a8d3f64f0a` |
| `nt3-4/cm/rdcucm.sys` | 705323 | `dfea5a24cf5aa710d221ff605aaa11b207b17ca1c72468d8b9686733fd665b51` |
| `nt3-4/cm/rdcucmf.inx` | 11569 | `dcb87f3513c062996a75d81cb281a3576c39a2d324652472c39988ddb4e20890` |
| `nt3-4/cm/rdcucmw.inf` | 9812 | `357f274bfe61dd2ec2a035465d391624d78e6b63ef10e7b1d0d4f1d3498a7295` |
| `nt3-4/cm/tbnet/nt31/oemsetup.inf` | 15056 | `d494448b647a99ccfc6d86a2546323cf7bd876cf8ed8f53a4e590f2f80a27673` |
| `nt3-4/cm/tbnet/nt31/rdcun31.sys` | 19580 | `e71518109f8f1e248d20b78392b093a63a0fdf0df5741e63459107949d7ae86a` |
| `nt3-4/cm/tbnet/oemsetup.inf` | 12957 | `1682c5a68c0a65c1de49901ea85af0586dc2eafc21264fd10c07b9c1ac8c4230` |
| `nt3-4/cm/tbnet/rdcunet.sys` | 17920 | `971801ab74e9a49594b4ffc6590ce6031fd52708b558f4d8c82585f314427a7b` |
| `nt3-4/rdcuehci.sys` | 255245 | `641caf7356028765e718b151cb7f10c1ee55d24d3dcdb594a546db75d172d982` |
| `nt3-4/rdcuehcw.inf` | 7620 | `4e7a9bc8ad383400f9f7f9ab9c3c856f8ca4a5cf84029b1f0beedf96fd900925` |
| `nt3-4/rdcumsc.sys` | 250816 | `82590354d3c8aca95e6a6839bdf1a7f16544e9974b50a89d9c9be1f8c6afdabf` |
| `nt3-4/rdcumscw.inf` | 4744 | `adb975bc9efb9dfe0d5bc313baacc9cd863a1cb30ebfb1e1ca07e1d3e5ac080f` |
| `nt3-4/rdcuusbd.sys` | 7168 | `e9162b2771d8eb68841a8a1ad09413331afbe78cd3eba24add6178ed3e8521e2` |
| `nt3-4/rdcuxhci.sys` | 615005 | `de5207dd7ab6a01c62c3161494e2f5b668e3a611458b4187ee8299a8d3f64f0a` |
| `nt3-4/rdcuxhcw.inf` | 26584 | `f58db3c9bc9ed19e9e1cc411aabf9b5665fe8b3b6bc492571d5665a6ef63e4d8` |
| `otherpkgs.txt` | 8153 | `2882cbb238ba2110a0407d261a59b2385951a9be88c844b08565187e91446584` |
| `readme.txt` | 27724 | `2141f09def3714d463ed2aa2052350292175eb9cbfa77233e64f7dccfe127392` |
| `tools/rdcuinst/RDCUDI.EXE` | 19574 | `2d574e317243f3dadfed1187cee4634c512cb2f3d52e12d51887889121afef70` |
| `tools/rdcuinst/RDCUFIN.EXE` | 679936 | `15609975b3c51555b810a1dca0d7dbd564edec98da081e916182534f5f5b8fc4` |
| `tools/rdcuinst/RDCUFN64.EXE` | 1040384 | `628fb698b3fed5fad5e1863f6eb77f8c00db4f3de2bd0cc0c4d57b63a99bc9e8` |
| `tools/rdcuinst/RDCUIN64.EXE` | 1776128 | `d18651a285db1402f1770c92d1a0ffb521873769ad216a42ddc6469676880734` |
| `tools/rdcuinst/RDCUINST.EXE` | 1131520 | `b91ebfbe640840233bc0beddfe565e3c1a73b25675474a9929e349692085363a` |
| `tools/rdcuinst/RDCUSC64.EXE` | 1744896 | `dac72099b4ac09bd2f0a43504771bf2fc98ae050532eae018c5d6010da39cec3` |
| `tools/rdcuinst/RDCUSCR.EXE` | 1110016 | `704ecd1cc012a235058b130c8bdcf0aaf7338c485355e37edf7553be550ce27a` |
| `tools/rdcuinst/RDCUWIZ.EXE` | 1249280 | `2f2beecf2ec21da7b1d1609b0d5bf5152a205ac270e3be70059bfe192cb25139` |
| `tools/rdcuinst/RDCUWZ31.EXE` | 1251840 | `e4fa863573cca0b6f089bb69404986562efcb48afab7af8ca5627a511745d7d8` |
| `tools/rdcuinst/RDCUWZ64.EXE` | 1916416 | `53d0c319dbb86aa165a4b3dac69e956616fb609ad24d675fb34f4dc869661f77` |
| `tools/rdcuinst/README.TXT` | 49626 | `302a12bc76a836f585323b2af420099f5b62548d6c5f6af8c2b2f4e6e7eeb421` |
| `tools/rdcumark/RDCUMARK.EXE` | 188416 | `40f5f67902501ff8d64d4f12b6aff6a6170430dacc716f1cbff547b6b05e429a` |
| `tools/rdcumark/RDCUMK64.EXE` | 217600 | `7a7849fcf3ba362562123775b1635b1de7d33bd7ad2b1d96e4186b0479266b7f` |
| `tools/rdcumark/README.TXT` | 4609 | `88af6632957108941890b8e4fb89ed287a105f9d45aae0fc85e85c63bcb7ddc9` |
| `tools/rdcuqual/QUALREP.BAT` | 3017 | `8494302d3c1076805ea84cdc2302e50826c3627eebdeb9c21753a8da2133bf32` |
| `tools/rdcuqual/RDCUQUAL.EXE` | 178494 | `3c20a18c00677e48b5b361ccc6034752e4ee61e50acd66626d1580052524135a` |
| `tools/rdcuqual/RDCUQUAL.TXT` | 41197 | `75cf085439f754989f1b4191630e7b1346f7212a736253046e02d3aa322bc71f` |
| `tools/rdcutree/RDCUTR31.EXE` | 809984 | `f98aff4bd3a485c41d5127fe79fc6f64f725ede5d753480e9e05d70211fe1313` |
| `tools/rdcutree/RDCUTR32.EXE` | 819200 | `fc22a9c42ef779eb98ba8e6a8d88398efc2546a1455313f9f9aa12ca1a15f9b6` |
| `tools/rdcutree/RDCUTR64.EXE` | 1103360 | `55a7372d95f7701ea817f0511c6da0fdace9b0dc265d9817590c01abad39d7b9` |
| `tools/rdcutree/README.TXT` | 38788 | `18362f5d3016f4c9920938d706fe99e9da60dbfe79a222c7700e1e10ce6fd6ae` |

## Release 0.1.9.0

[releases/0.1.9.0/](0.1.9.0/) holds the exact files from the base download.

- Release source (rdc-usb-windows) is commit `1269e17753f8aa5981a16f3de5e505d2c1c2b4c2`.
- Release scope is `noboot`.
- rdc-usb-core (xHCI) is pinned at `c343f8884989aed4e43c2f3568d819ecc7b00e9e`.
- rdc-usb-core (EHCI) is pinned at `c343f8884989aed4e43c2f3568d819ecc7b00e9e`.
- rdc-usb-function-drivers is pinned at `dae9227545a01400ee29e46c07ab94d435592930`.

Gates passed on the signed download (SHA-256 `6bf4c1f67ded65e87e1a153296a93aa8bef93d0ffbbf18e21bff9aaf1a9470dc`), every leg on this download, except as follows. The upgrade legs x98-2000-single-setup and x98-xp-single-setup are recorded as passed in the product by maintainer exception for a rig defect: Setup refused before the finish with exit 1 and the 0.1.9.0 refusal text, which the rig's text check (single_run.py) still matched against the 0.1.8.0 wording; every other check passed, including the reinstall after the finish (exit 3, controller service present, no journal); the rig check is corrected on the next release line. The upgrade leg x98-98se-x98gone-late is recorded by maintainer exception, not caused by an installed RDC driver, cause open: in three runs (two on this download, one control with the 0.1.8.0 download as the candidate) Windows 98 SE stopped with exception 0E in IOS (0028:C003C413, called from voltrack) while the rig ran the xHCI98 uninstaller in its prime boot, before this package's Setup ran; no RDC driver was installed or loaded, and the rig, fixture, xHCI98 and image inputs equal those of 0.1.8.0's passing run. The stress leg xp-xhci failed its restart-controller check in the first round because the USB Tree's device walk at the confirm came back incomplete just after the UAS unplug and the Tree refused the restart safely; its rerun passed every check. The optional stress leg xp-ehci-inbox-uas, new in this release, failed in both runs: with Windows' own USB 2.0 driver a UAS disk pulled during a write left the write waiting for minutes or for good. This is Windows XP's behaviour on a surprise removal during a buffered write, not a fault of an RDC driver: two control legs with the same rig, the same Windows USB 2.0 driver and a plain Bulk-Only stick bound to Windows' own `usbstor.sys`, no RDC storage driver bound, on this download, left the write waiting in 3 of 6 runs (`xp-ehci-inbox-bot-rm`, runs `uasfix-bot-rm-1` to `-3`, 1 of 3; `xp-ehci-inbox-bot-fixed`, runs `uasfix-bot-fx-1` to `-3`, 2 of 3); see the install legs record. The optional stress legs me-uas-surprise and 98se-uas-stall were not started in the first round (placed where no guest runs) and ran again on guest box 2: me-uas-surprise passed; 98se-uas-stall is FAIL as read, a rig fault, recorded by maintainer exception: the driver's timeout fired (stall-timeout passed) and the disk answered afterwards; the rig did not see DOS's Abort/Retry/Fail question, the known rig fault of the stalled-device reading. The install legs me and me-uas froze on guest box 3 (TCG only) and were run again on guest box 2, where both passed (me-uas on its second run there; the first stopped after the planned unplug, which resembles issue 0002). The F6 install readings from this release's own floppy images (design record 0274) are in the install legs record: Windows XP SP3, XP x64 and Windows 2000 SP4 passed; Windows 2000 SP3 is recorded by maintainer exception: in most Windows 2000 runs, with this release's image and with the 0.1.8.0 image alike, Windows restarted by itself during graphical Setup (2 of the 13 runs that reached the product key went past that point), a restart whose cause is not established and which does not follow the driver. The rdc-usb-core 0.1.7.0 standby on Windows XP was read on the released files, on every check that does not need the test build's log; the Windows 95 and NT 4.0 UHCI and OHCI readings and the forced start refusals stay as readings of pre-cut builds at the same core commit by maintainer exception.

Install legs of the download: [docs/testing/release-install-0.1.9.0.md](../docs/testing/release-install-0.1.9.0.md).

Windows x64 signing certificate thumbprint `72631CD4C2BBFE8D2B9DC2128ED4F7147C363C55`.

| Download | Bytes | SHA-256 |
|---|---:|---|
| `rdc-usb-windows-0.1.9.0.zip` | 14222361 | `6bf4c1f67ded65e87e1a153296a93aa8bef93d0ffbbf18e21bff9aaf1a9470dc` |
| `rdc-usb-f6-2kxp-x86-0.1.9.0.img` | 1474560 | `b304b92a22e1fee3bb4d2a1f46ff590b5c19495dabd5c50d0d456888beffd146` |
| `rdc-usb-f6-2kxp-x64-0.1.9.0.img` | 1474560 | `d7bd5bea6fb82a81e3cf5ab622c9b390e5044c97ea6a004065cdbadea29401ea` |

Compared with snapshot 0.1.8.0: 9 unchanged, 3 added, 1 removed, 173 changed.

| Path | Bytes | SHA-256 |
|---|---:|---|
| `95/RDCUPFW.VXD` | 13469 | `f24636104f910be9ed1bdb8e4d8cd45519648a516c64b35b8a2d75aa0d99f50e` |
| `95/cm/rdcucm.sys` | 705499 | `393b13cf71ed0d9cd00cb3561e0e117813aeb45e04e422bd83c86d00fd63ef82` |
| `95/cm/rdcucmw.inf` | 9812 | `44ffdd5e27c1f5618578ed262a7b371ddc08a19b1be84af46fe0e473fb5c9b61` |
| `95/cm/tbnet/rdcun95.inf` | 1107 | `1e8a153b41296794659966abef7369a23c3648a51095ea5ee198b12dcc82bc83` |
| `95/cm/tbnet/rdcun95.sys` | 16896 | `73735ea4869c1e294ca8c41da9e1b30bb885fa06f58f32ee688d5725368795b7` |
| `95/rdcuehci.sys` | 267949 | `f73c0622f70cc4a3c3c9536dc4c2bd57c42be17476c831f1edf7c16fc6abdd0a` |
| `95/rdcuehcw.inf` | 7620 | `e118a601c899887400aefb57c35e670e80c36ba71084899279d5210bd3654913` |
| `95/rdcumsc.sys` | 253792 | `3f32e59294d769adb9611181b663785ebe8f94eb0e6987c060e2124e2a9fa6a7` |
| `95/rdcumscw.inf` | 4744 | `fb9deda7061b866a0822bff6b27186efc8963c7516913c76c3d1b622172d378e` |
| `95/rdcumsio.pdr` | 15251 | `8b082f7e8274bdbc27123b4549c96b8a44a6b392a32144c5391290052922880a` |
| `95/rdcumsiw.inf` | 1114 | `747f8f6e88248ba347b5817e854384b6c6c0dc0833146398dc8a5003cb972cbf` |
| `95/rdcupg.dll` | 8436 | `55d3fc0d1fd8ec41d2d896ad3bd1c1dfc3ffb65a8d8e9bdc656f4d99358aebb6` |
| `95/rdcuusbd.sys` | 7168 | `cefbf0ecb47fabf8c18f64940c0a31591f7e10cd82f4488f31d035e9075d25a4` |
| `95/rdcuxhci.sys` | 625117 | `44a306aea2d2b69fb45e5a1819b74d5b8cd83b0f677e71ac531aefd0f9442906` |
| `95/rdcuxhcw.inf` | 26665 | `401829139d083aeec49da999161338331059df9f82554c43932c94bbc7293f80` |
| `98-me/RDCUMSBT.TXT` | 392 | `1f9fa9ae921820537f14094bb5fadf059794f8086e01cc996cf621de1ced4c0f` |
| `98-me/cm/RDCUPFW.VXD` | 13469 | `f24636104f910be9ed1bdb8e4d8cd45519648a516c64b35b8a2d75aa0d99f50e` |
| `98-me/cm/rdcucm.inf` | 17593 | `e932bcc692f83cd8b6276d2134a722d608d0e3c21c591fb60185022aa0e2ea07` |
| `98-me/cm/rdcucm.sys` | 705499 | `393b13cf71ed0d9cd00cb3561e0e117813aeb45e04e422bd83c86d00fd63ef82` |
| `98-me/cm/tbnet/rdcunet.inf` | 5624 | `65356355e86ca33b0520c6e1bd5fd29c760c676a37ce76796555e72bde9284d4` |
| `98-me/cm/tbnet/rdcunet.sys` | 23212 | `72bc5ce209e50530999fef9e82c14db88c8f21f40d535f95e2058c2d2d28d38b` |
| `98-me/fe/rdcuxhci.inf` | 48876 | `462e0039483c9f39a9918be1ba77444d9595b0eedc32bce8d8d9b7d76affb526` |
| `98-me/rdcuas.inf` | 5968 | `e8045a6448e6a4379eabea958079b25468dbf40224b05b4e2f314c41814971a7` |
| `98-me/rdcuas.sys` | 195168 | `f5bd30a5670f76ff7a055cd37d3bb47c39a9df50725aecc1a55668d5e738b484` |
| `98-me/rdcuasio.inf` | 2089 | `6253ba9a67a834c2058be130cd96f5934833c8f0bddbf93b4fa994cebaf33671` |
| `98-me/rdcuasio.pdr` | 7849 | `bc3570f50d7deb88ea56305af62c98066ad8d4dc318a6c178c2de4a21bc05d21` |
| `98-me/rdcuehci.inf` | 7527 | `99995f660fe46998af7782b68368f8da80a1fb8d0230f75073015c5f3c6f8bbe` |
| `98-me/rdcuehci.sys` | 267949 | `f73c0622f70cc4a3c3c9536dc4c2bd57c42be17476c831f1edf7c16fc6abdd0a` |
| `98-me/rdcumsc.inf` | 3899 | `f7edb5a3e456c225693a51f6158de29b0d3b29c78ea04ab0e6cce78e23c0eacb` |
| `98-me/rdcumsc.sys` | 253792 | `1c9b697d235a86bf4dd18f955d2f3524d547d61bb71911bcb037dac364494281` |
| `98-me/rdcumsio.inf` | 2004 | `4e86e6def19356bc002ccb10e88664c145cfbf1a4670f32d4a74d9683f6e6c6f` |
| `98-me/rdcumsio.pdr` | 15251 | `8b082f7e8274bdbc27123b4549c96b8a44a6b392a32144c5391290052922880a` |
| `98-me/rdcuxhci.inf` | 49361 | `c8d7b8922a44c0fa8a93ea8e41ef7f27b753bf8f2a8d243854c693c39a4e277c` |
| `98-me/rdcuxhci.sys` | 625117 | `44a306aea2d2b69fb45e5a1819b74d5b8cd83b0f677e71ac531aefd0f9442906` |
| `INSTALL.BAT` | 5077 | `19c99f898903497b43707fc8ef01c0107eaf6d86f8143acb486a83fe45525e61` |
| `INTEGRATE.TXT` | 11318 | `6dea94bbc4bdd42cbc35a4124bd5c4970006aceb5a44755ad46579e7c22ab0c6` |
| `LICENSE` | 18431 | `189b1af95d661151e054cea10c91b3d754e4de4d3fecfb074c1fb29476f7167b` |
| `LICENSE-docs.md` | 2752 | `0d80b1bc69363ea26a544b8f0b0d46539b90ffbd50894b098358381ee59968a1` |
| `SETTINGS.TXT` | 34381 | `5f217af9aec1f79431fba380f76739882c9524661be397c9b01919eaf18e37a7` |
| `SETUP.EXE` | 78336 | `f9fd13da2aa0623d38899aa4e618155d9e21cb45978998269042a9fc29a59f9b` |
| `SHA256.TXT` | 17127 | `25a747cf669faa40dbcc2ebe80c12db3cc9afca251198de7907af8152b7369ee` |
| `USBDRV/audio/95/rdcuau95.inf` | 1085 | `090cf12095c60a945599ccb9621b82b7b8e129820e1224147b4ec1a456f20fdb` |
| `USBDRV/audio/95/rdcuaud.sys` | 134240 | `7b8971a1ee2463becbd06f651c7a2ec3f90f721e710b69272dbad0b78e7fa492` |
| `USBDRV/audio/98-me/rdcuaud.inf` | 11763 | `e22957e6b4d146044b2da160e9342b296fc15cf3a9fcdcc550763e982927203d` |
| `USBDRV/audio/98-me/rdcuaud.sys` | 134240 | `6a69a0cf283a3aa731e2ef712b9007bf34a132f510ac1b0607ce044bc2972666` |
| `USBDRV/audio/nt-x64/rdcuaud.cat` | 2377 | `15be5bfec7aec1212199828fcf21b52bb541c5e715f96923e4b0ea6f72c96a52` |
| `USBDRV/audio/nt-x64/rdcuaud.inf` | 11763 | `e22957e6b4d146044b2da160e9342b296fc15cf3a9fcdcc550763e982927203d` |
| `USBDRV/audio/nt-x64/rdcuaud.sys` | 172616 | `877dab4395144dc741187e6314d605b85d5778f83f8e2a35cf1f1b580c303096` |
| `USBDRV/audio/nt-x86/rdcuaud.inf` | 11763 | `e22957e6b4d146044b2da160e9342b296fc15cf3a9fcdcc550763e982927203d` |
| `USBDRV/audio/nt-x86/rdcuaud.sys` | 134240 | `6a69a0cf283a3aa731e2ef712b9007bf34a132f510ac1b0607ce044bc2972666` |
| `USBDRV/audio/nt3-4/rdcuaud.sys` | 134240 | `7b8971a1ee2463becbd06f651c7a2ec3f90f721e710b69272dbad0b78e7fa492` |
| `USBDRV/audio/nt3-4/rdcuauwn.inf` | 1074 | `ad9f3842d5f14d159f74e67c4f67ab8429ff796f0a3297d81a6696d6cb6d3e45` |
| `USBDRV/cdc/nt-x64/rdcucdc.inf` | 9625 | `ec84d5a20e309b73b0557d5caaa729282431afb83bb4efbc9ca51f7076742146` |
| `USBDRV/cdc/nt-x86/rdcucdc.inf` | 9625 | `ec84d5a20e309b73b0557d5caaa729282431afb83bb4efbc9ca51f7076742146` |
| `USBDRV/cdc/nt-x86/rdcucdcm.inf` | 8450 | `1a75bde22040b26909117940c1811cd26645202112d0dd997ba7a49e21bbb8ec` |
| `USBDRV/floppy/98-me/rdcuflp9.inf` | 1332 | `e331962333c837f4098984702b0e39cb87803a828a6e2abcf2e38fb997f88a27` |
| `USBDRV/floppy/98-me/rdcuflpm.inf` | 1240 | `c0fbbc532e0bec6b6a82126d04ffe36726392a7b314e77ebfa8e057b48d937f3` |
| `USBDRV/gamepad/98-me/rdcupad.sys` | 27136 | `243acdf1f3eb9801136a86f12826d66de2ca53f769f8e12a07e2743ea8848861` |
| `USBDRV/gamepad/98-me/rdcupad9.inf` | 11079 | `a831e0ba3ba57730e2a73025a39c1c6ba06b229143b71788b26a7f927112bea6` |
| `USBDRV/gamepad/nt-x64/rdcupad.cat` | 2379 | `3d50a5ea5529eea02382d66f2cee653e531630e1b02ff6870992ea53f9062abc` |
| `USBDRV/gamepad/nt-x64/rdcupad.sys` | 36936 | `257660d852eac5eb3fe0f646dddd74f15de5618c5dbe6cbd9f6fd6167bf29090` |
| `USBDRV/gamepad/nt-x64/rdcupadx.inf` | 7889 | `05bd9ad544858764b3ebab81794cf79f524328cfb4fcf2e9c771ba53d21bc659` |
| `USBDRV/gamepad/nt-x86/rdcupad.sys` | 27136 | `243acdf1f3eb9801136a86f12826d66de2ca53f769f8e12a07e2743ea8848861` |
| `USBDRV/gamepad/nt-x86/rdcupad2.inf` | 11063 | `5e627df5bff27912f9ed3de3a343678dbf31f61eefb5b7b7dc3afd9406cbf90c` |
| `USBDRV/gamepad/nt-x86/rdcupadx.inf` | 7889 | `05bd9ad544858764b3ebab81794cf79f524328cfb4fcf2e9c771ba53d21bc659` |
| `USBDRV/hid/95/hidclass.sys` | 56736 | `270133951b92cdc8a53ec030f83a954d08d0cc1c76d11a159268e00f73d2ee79` |
| `USBDRV/hid/95/rdcuhdu.inf` | 3308 | `49d7bd03e49af2e61743de31d4e285ba679295bef37ddc742ee915af41251841` |
| `USBDRV/hid/95/rdcuhdu.sys` | 56800 | `4685aab38ad3bf8f2fd9fd09b5219b80c3429c38af65c00105e339b78488ec16` |
| `USBDRV/hid/nt3-4/hidclass.sys` | 56736 | `270133951b92cdc8a53ec030f83a954d08d0cc1c76d11a159268e00f73d2ee79` |
| `USBDRV/hid/nt3-4/rdcuhdu.inf` | 3308 | `49d7bd03e49af2e61743de31d4e285ba679295bef37ddc742ee915af41251841` |
| `USBDRV/hid/nt3-4/rdcuhdu.sys` | 56800 | `4685aab38ad3bf8f2fd9fd09b5219b80c3429c38af65c00105e339b78488ec16` |
| `USBDRV/midi/95/rdcumd95.inf` | 642 | `f47b21ff1c04c07997ee5186dfabaa597541ed8135ace2a8f9de94d05089c3d9` |
| `USBDRV/midi/95/rdcumidi.sys` | 58944 | `c624a925d2836e05220835ada005c9c58b348ddf2eca5540477d7326c9fdf5d4` |
| `USBDRV/midi/98-me/rdcumidi.inf` | 5356 | `52225fdb29d828026632ee9d4f39038160b156c023f01ecef02fcb7f803dbc21` |
| `USBDRV/midi/98-me/rdcumidi.sys` | 58944 | `186096577d59dcf039fd05c12ecb5553d0113380b7962c4212e4a48a508bc48f` |
| `USBDRV/midi/nt-x64/rdcumidi.cat` | 2381 | `25f907264e979a58bd75382cbe10b0226cfbcc779541ab2737655b02f21ad671` |
| `USBDRV/midi/nt-x64/rdcumidi.inf` | 5356 | `52225fdb29d828026632ee9d4f39038160b156c023f01ecef02fcb7f803dbc21` |
| `USBDRV/midi/nt-x64/rdcumidi.sys` | 71752 | `2ff543bf030409c9218cda837623ac9ed5ee6a1cae089d188d0a19502853d382` |
| `USBDRV/midi/nt-x86/rdcumidi.inf` | 5356 | `52225fdb29d828026632ee9d4f39038160b156c023f01ecef02fcb7f803dbc21` |
| `USBDRV/midi/nt-x86/rdcumidi.sys` | 58944 | `186096577d59dcf039fd05c12ecb5553d0113380b7962c4212e4a48a508bc48f` |
| `USBDRV/midi/nt3-4/rdcumdwn.inf` | 686 | `7dc70e50c32ddab96abde2208d3fa89242e73411715debfce2ca5d6ca26e64d1` |
| `USBDRV/midi/nt3-4/rdcumidi.sys` | 58944 | `c624a925d2836e05220835ada005c9c58b348ddf2eca5540477d7326c9fdf5d4` |
| `USBDRV/network/nt-x64/rdcurnds.inf` | 2873 | `964813e7ef5affc7a3fa4f7d314a88ca0180522c292dbbaa4fba878690b581ee` |
| `USBDRV/network/nt-x86/rdcurnds.inf` | 2873 | `964813e7ef5affc7a3fa4f7d314a88ca0180522c292dbbaa4fba878690b581ee` |
| `USBDRV/printer/95/rdcuprmn.dll` | 28672 | `4f9c8808ce1ca160540e09d6053f5b71cde4f0ee55e215afe47e609e197cc700` |
| `USBDRV/printer/95/rdcuprn.sys` | 47968 | `fa8ff65e3ae31ca1438fca08faaf5eda7a1772fba1a3398a74c5850faaf6eab5` |
| `USBDRV/printer/95/rdcuprnw.inf` | 1348 | `173cc2cc58bfa1bdcb9aa1199d0be29701d667d661da35c772fb937d5972b48b` |
| `USBDRV/printer/98-me/rdcuprmn.dll` | 28672 | `ed84d7312a813775ee97c72303d9333c8a871c6368c751a69bf5c5a54296347d` |
| `USBDRV/printer/98-me/rdcuprn.inf` | 2655 | `ae0ab63f7b0be92a7cf2dfe179d2b2de40df8f6ccd57b745c385ed5eb8785c9e` |
| `USBDRV/printer/98-me/rdcuprn.sys` | 47968 | `70fcc016343e2d952b9551e8a39424c4bcf64733dd1cefcf37d5f415ae2c4860` |
| `USBDRV/printer/98-me/rdcuprnm.inf` | 1114 | `3a8a677e599011d7285b10dc92798c261063753dc630b1b1e247b35615b42990` |
| `USBDRV/printer/nt3-4/rdcuprmn.dll` | 28672 | `4f9c8808ce1ca160540e09d6053f5b71cde4f0ee55e215afe47e609e197cc700` |
| `USBDRV/printer/nt3-4/rdcuprn.sys` | 47968 | `fa8ff65e3ae31ca1438fca08faaf5eda7a1772fba1a3398a74c5850faaf6eab5` |
| `USBDRV/printer/nt3-4/rdcuprnw.inf` | 1348 | `173cc2cc58bfa1bdcb9aa1199d0be29701d667d661da35c772fb937d5972b48b` |
| `USBDRV/ptp/98-me/rdcuptpm.inf` | 1965 | `c796250918fb94bf540b8b0be8c5fa86418888644695073b22bd75e164938a7d` |
| `USBDRV/rdc-usb-function-drivers.cer` | 936 | `f1184b06ba9b03804bcb20a1df0a4519831e3a20f03524665face9be7fdd1904` |
| `USBDRV/serial/95/rdcuser.sys` | 76256 | `fcfa04011a8a6baf8e0422e935c7aff6aed369ef73463df3de013a725a5acb62` |
| `USBDRV/serial/95/rdcuserw.inf` | 5225 | `5dd1745189f27da617915b9692a46f6b99c2364a93b925e175e75064c16c7b50` |
| `USBDRV/serial/98-me/rdcuser.sys` | 76256 | `47e18292856a8986e7518131a0ffb170e6906e29f05bc260d841f8be29b6616a` |
| `USBDRV/serial/98-me/rdcuser9.inf` | 11967 | `b86b4cd003751bfdf4b225e4ca1305377a0468817cff7f54f96174bfaca386d6` |
| `USBDRV/serial/nt-x86/rdcuser.sys` | 76256 | `47e18292856a8986e7518131a0ffb170e6906e29f05bc260d841f8be29b6616a` |
| `USBDRV/serial/nt-x86/rdcuser2.inf` | 2644 | `6c455f0576182aed08079b81a9271cf06aa8b1b10a28e7b76ab5da84f8d46b2b` |
| `USBDRV/serial/nt3-4/rdcuser.sys` | 76256 | `fcfa04011a8a6baf8e0422e935c7aff6aed369ef73463df3de013a725a5acb62` |
| `USBDRV/serial/nt3-4/rdcuserw.inf` | 5225 | `5dd1745189f27da617915b9692a46f6b99c2364a93b925e175e75064c16c7b50` |
| `USBDRV/storage/98-me/rdcumsc.sys` | 253792 | `1c9b697d235a86bf4dd18f955d2f3524d547d61bb71911bcb037dac364494281` |
| `USBDRV/storage/98-me/rdcurtsm.inf` | 2692 | `9672099a615be0fd8dcf528050291ea78c07b9c036ea7cfc6799ca3e22a8867a` |
| `USBDRV/test/uac1/98-me/README.TXT` | 1330 | `7a6ee9402a5f10010a28c92a88599a5fd7bb9ec3bf2fbb9151b38134553f006c` |
| `USBDRV/test/uac1/98-me/rdcuuac1.inf` | 4085 | `6232ae02838f41aec28277de7dd68b77a788821e67cddcc90153bd753ab9c2b1` |
| `USBDRV/test/uac1/98-me/rdcuuac1.sys` | 68928 | `5c9ebaec43b5f3b00f52aa800b92a36febf7982f3aa8d152c6314898d21f9fdf` |
| `USBDRV/video/98-me/rdcucam.exe` | 28672 | `20a98963655320259ac7977ce923df29f7a355f0d02e5497efe7056bd6479ab5` |
| `USBDRV/video/98-me/rdcuvdu.inf` | 4464 | `50b04279d83e413051d838094d6d09dcc0b498397a557659f80377db66a36ab6` |
| `USBDRV/video/98-me/rdcuvdu.sys` | 62208 | `48ba232cc4bb6ac1f4fedb8b4d3ad4abd1b6fd3f568d6b7c842cccd2840a7eb1` |
| `USBDRV/video/nt-x86/rdcucam.exe` | 28672 | `20a98963655320259ac7977ce923df29f7a355f0d02e5497efe7056bd6479ab5` |
| `USBDRV/video/nt-x86/rdcuvdu.inf` | 4464 | `50b04279d83e413051d838094d6d09dcc0b498397a557659f80377db66a36ab6` |
| `USBDRV/video/nt-x86/rdcuvdu.sys` | 62208 | `48ba232cc4bb6ac1f4fedb8b4d3ad4abd1b6fd3f568d6b7c842cccd2840a7eb1` |
| `nt-x64/cm/rdcucm.cat` | 2358 | `faf33f346a96cdf5bc7cdc563073a8156f317bf0cfc3b70de5acf004ab152211` |
| `nt-x64/cm/rdcucm.inf` | 13286 | `d1864b128b387add5d90a9f57e0538508c6c2da0b0d1eed25bf18a81b7dd570e` |
| `nt-x64/cm/rdcucm.sys` | 727096 | `0bba6f10abc8c8ed32ed30bede6280045dfaa4e70191f54fff9c9f4a27b597fc` |
| `nt-x64/cm/rdcucmf.cat` | 2360 | `3923b89c0c69dd93267317515611923f77d136c749f5b373191bc198b656c851` |
| `nt-x64/cm/rdcucmf.inx` | 10499 | `c7592ba8a7742738fd2fa37f3a9c972609d77d259ef9c857d30236da3d3727dc` |
| `nt-x64/cm/tbnet/rdcunet.cat` | 2694 | `13c7a0ea3e0ca446fbb3d0ffb91a851b193bed843e719ca43f815f477fc710f2` |
| `nt-x64/cm/tbnet/rdcunet.inf` | 3679 | `928d5abba5bfcd5fd634d0a75b58bc4fd61b95b6ec454e267c5e4308c8544a87` |
| `nt-x64/cm/tbnet/rdcunet.sys` | 25144 | `9d6fb1938aa65bf9fce0024f1892e04e5578a0f5877cb8befbf20bcf1f68e052` |
| `nt-x64/cm/tbnet/rdcunet6.sys` | 25144 | `51b1b6a850c50685f4b9f760836e9b819879eedff7bf29bc35e6bac999fe9393` |
| `nt-x64/rdcuas.cat` | 2373 | `184fecca947f32ba65bd238fb120518a47d9369d9db9d4a1ca6a6d97c9c8e493` |
| `nt-x64/rdcuas.inf` | 5968 | `e8045a6448e6a4379eabea958079b25468dbf40224b05b4e2f314c41814971a7` |
| `nt-x64/rdcuas.sys` | 144968 | `db3f326c00723ff9eba6b38d4b49e963e4156474a1ad4f62d373415d57588cbd` |
| `nt-x64/rdcuflpn.inf` | 1291 | `ee194bc7cda3e738538e586f154529a6bb74c298da2073f3a1157232019cf0d6` |
| `nt-x64/rdcutest.cer` | 926 | `c7b3709529cb8defea354bed49969bb1df6928ad1e128662eb40e70c262b0fff` |
| `nt-x64/rdcuxhci.cat` | 2366 | `c6aacf4e8e71e37656fe35058cec5f57abba88da9775bf6cff26977525ecc261` |
| `nt-x64/rdcuxhci.inf` | 12570 | `da6bd4571ed3c0896d0b74906902ef2af031bd58ac64acb4f1f5378779aa0154` |
| `nt-x64/rdcuxhci.sys` | 703032 | `4ac6537407180c430a9e7bc7e350b624c59a40e87cead97119110b7cf2f76efe` |
| `nt-x64/txtsetup.oem` | 2648 | `c009333a8b332d229daf2080389d8c8770e8829f58025689df910424ec59feac` |
| `nt-x86/cm/RDCUPFW.SYS` | 13564 | `b048cb6dab2a4b674c6d658f25df6eea430bbd80606d02977eefbaf34eb5981a` |
| `nt-x86/cm/rdcucm.inf` | 17593 | `e932bcc692f83cd8b6276d2134a722d608d0e3c21c591fb60185022aa0e2ea07` |
| `nt-x86/cm/rdcucm.sys` | 705499 | `393b13cf71ed0d9cd00cb3561e0e117813aeb45e04e422bd83c86d00fd63ef82` |
| `nt-x86/cm/rdcucmf.inx` | 11569 | `27c2698017a2cbb24dcffce6f980908b75f30dc96572392f64c416420618d924` |
| `nt-x86/cm/rdcuhlpr.sys` | 6912 | `0820481d8c66c64a692f4f7a128c0848ae87a11d2e7c4f0e3dfedb3a6271880a` |
| `nt-x86/cm/tbnet/rdcunet.inf` | 5624 | `65356355e86ca33b0520c6e1bd5fd29c760c676a37ce76796555e72bde9284d4` |
| `nt-x86/cm/tbnet/rdcunet.sys` | 23212 | `72bc5ce209e50530999fef9e82c14db88c8f21f40d535f95e2058c2d2d28d38b` |
| `nt-x86/cm/tbnet/rdcunet6.sys` | 18432 | `b978102b416ff0c6ffe00d6078ddee29ff87a19c99fe4177cfa504ce6cff12c7` |
| `nt-x86/rdcuas.inf` | 5968 | `e8045a6448e6a4379eabea958079b25468dbf40224b05b4e2f314c41814971a7` |
| `nt-x86/rdcuas.sys` | 195168 | `f5bd30a5670f76ff7a055cd37d3bb47c39a9df50725aecc1a55668d5e738b484` |
| `nt-x86/rdcuehci.inf` | 7527 | `99995f660fe46998af7782b68368f8da80a1fb8d0230f75073015c5f3c6f8bbe` |
| `nt-x86/rdcuehci.sys` | 267949 | `f73c0622f70cc4a3c3c9536dc4c2bd57c42be17476c831f1edf7c16fc6abdd0a` |
| `nt-x86/rdcuflpn.inf` | 1291 | `ee194bc7cda3e738538e586f154529a6bb74c298da2073f3a1157232019cf0d6` |
| `nt-x86/rdcuhlpr.sys` | 6912 | `0820481d8c66c64a692f4f7a128c0848ae87a11d2e7c4f0e3dfedb3a6271880a` |
| `nt-x86/rdcuxhci.inf` | 49361 | `c8d7b8922a44c0fa8a93ea8e41ef7f27b753bf8f2a8d243854c693c39a4e277c` |
| `nt-x86/rdcuxhci.sys` | 625117 | `44a306aea2d2b69fb45e5a1819b74d5b8cd83b0f677e71ac531aefd0f9442906` |
| `nt-x86/txtsetup.oem` | 7275 | `1a67558cb5bd44270f57dfbe8ab084340251e6e94d19346bc276000757eea410` |
| `nt3-4/cm/rdcucm.sys` | 705499 | `393b13cf71ed0d9cd00cb3561e0e117813aeb45e04e422bd83c86d00fd63ef82` |
| `nt3-4/cm/rdcucmf.inx` | 11569 | `27c2698017a2cbb24dcffce6f980908b75f30dc96572392f64c416420618d924` |
| `nt3-4/cm/rdcucmw.inf` | 9812 | `44ffdd5e27c1f5618578ed262a7b371ddc08a19b1be84af46fe0e473fb5c9b61` |
| `nt3-4/cm/tbnet/nt31/oemsetup.inf` | 15025 | `3f16dc43e83e979167933b2c9a43cf4d65949fb220a44e993b6d27350bb479b9` |
| `nt3-4/cm/tbnet/nt31/rdcun31.sys` | 19580 | `2228e19d0a138a6a303513cfe1679a83ef3e220d5f6bce43a272288280514180` |
| `nt3-4/cm/tbnet/oemsetup.inf` | 12957 | `1682c5a68c0a65c1de49901ea85af0586dc2eafc21264fd10c07b9c1ac8c4230` |
| `nt3-4/cm/tbnet/rdcunet.sys` | 17920 | `2e1d093ac80067af453725ce678afe6f96630a93fd4adfede4cd636e7b774816` |
| `nt3-4/rdcuehci.sys` | 267949 | `f73c0622f70cc4a3c3c9536dc4c2bd57c42be17476c831f1edf7c16fc6abdd0a` |
| `nt3-4/rdcuehcw.inf` | 7620 | `e118a601c899887400aefb57c35e670e80c36ba71084899279d5210bd3654913` |
| `nt3-4/rdcumsc.sys` | 253792 | `3f32e59294d769adb9611181b663785ebe8f94eb0e6987c060e2124e2a9fa6a7` |
| `nt3-4/rdcumscw.inf` | 4744 | `fb9deda7061b866a0822bff6b27186efc8963c7516913c76c3d1b622172d378e` |
| `nt3-4/rdcuusbd.sys` | 7168 | `cefbf0ecb47fabf8c18f64940c0a31591f7e10cd82f4488f31d035e9075d25a4` |
| `nt3-4/rdcuxhci.sys` | 625117 | `44a306aea2d2b69fb45e5a1819b74d5b8cd83b0f677e71ac531aefd0f9442906` |
| `nt3-4/rdcuxhcw.inf` | 26665 | `401829139d083aeec49da999161338331059df9f82554c43932c94bbc7293f80` |
| `readme.txt` | 30275 | `47c8f0f0dd84df08f7b96d163dd000ea63430f48b89134eee0d1807d771aa1c2` |
| `tools/rdcuinst/RDCUDI.EXE` | 19574 | `d1e462df0cbe1a018a62c1668a758ddce51a53167e841f459e2582f1816c3939` |
| `tools/rdcuinst/RDCUFIN.EXE` | 688128 | `ab8c2f17e400544cf6901567619f33cedafc9b91f7f3d04f27bb6288bebded70` |
| `tools/rdcuinst/RDCUFN64.EXE` | 1054208 | `94fcab1f0ff921440163d7f8aa7146abeabc55bccd41fee99abd2b1e61c57646` |
| `tools/rdcuinst/RDCUIN64.EXE` | 1787392 | `8686e48d9112d3edac11df663882cdada27234f98e63c2433f8cf2120d6129f4` |
| `tools/rdcuinst/RDCUINST.EXE` | 1139200 | `21ee176285fa3df36422da31447d5e4e144b261248689456e1970a19053a8da6` |
| `tools/rdcuinst/RDCUSC64.EXE` | 1755648 | `7d6113831dbd7ced84184fe66e3ef8d71b3d13cdc437d94b67f514a8e56d84b2` |
| `tools/rdcuinst/RDCUSCR.EXE` | 1117696 | `355e2c6c913dddbdf0be478a5d57a01408e12d7ed6f578ec3f581db355b55170` |
| `tools/rdcuinst/RDCUWIZ.EXE` | 1257472 | `a950aa974f131d722691d1744b36b21ed205f78a344369bd172f612563f2d0fe` |
| `tools/rdcuinst/RDCUWZ31.EXE` | 1260544 | `ff34cafc7c9078a1f7aa84da56c69b207b0ed85e3734a8d81b143d6f09b60463` |
| `tools/rdcuinst/RDCUWZ64.EXE` | 1928704 | `e5d2373a02aebd830bfe2216e1ae22f8ef16c4c7c84ab0f493e9e7bb8165babc` |
| `tools/rdcuinst/README.TXT` | 50083 | `aea958f2bfb8755c7f0c7d7510c4cabbd707475e55d956126ae37fad12f6aac2` |
| `tools/rdcumark/RDCUMARK.EXE` | 188416 | `ca28e05382469bdb2a1f383e9f96c7a8936ef61c70ea84ca993c8460473ef1ea` |
| `tools/rdcumark/RDCUMK64.EXE` | 217600 | `0632b696bfa4d970b86a1b6c29978a8d6853d87416dab98b327eeac48c6ad02f` |
| `tools/rdcumark/README.TXT` | 4609 | `88af6632957108941890b8e4fb89ed287a105f9d45aae0fc85e85c63bcb7ddc9` |
| `tools/rdcuqual/QUALREP.BAT` | 3017 | `8494302d3c1076805ea84cdc2302e50826c3627eebdeb9c21753a8da2133bf32` |
| `tools/rdcuqual/RDCUQUAL.EXE` | 178494 | `1e44a66978e4e6c5f05761a62970c4d28840c6d71b4e75441945d7f1ae36160d` |
| `tools/rdcuqual/RDCUQUAL.TXT` | 41112 | `f49ac0a22994797068b9c54aedfcc251393f74ecc0416aa52b5b6da08ca150c7` |
| `tools/rdcutree/RDCUTR31.EXE` | 818688 | `c4bec96a8c7393c9d63f112fe8e62a2caa8d8e9605562dd60b9d4d2f96b15589` |
| `tools/rdcutree/RDCUTR32.EXE` | 827392 | `5db35a586d55c04f6cd3b03a00ed0580fab04ebb02e88a2aa750f0760b28ce92` |
| `tools/rdcutree/RDCUTR64.EXE` | 1113600 | `748159048263fd4468ec6a4a4b9b9745c56a4b33c496733d4c8e03a08449bc02` |
| `tools/rdcutree/README.TXT` | 38776 | `bd83b7b98bdd7c5eaba931ccb99bbaab01763fe1c208d563ade547527e2477b3` |

## Release 0.2.0.0

[releases/0.2.0.0/](0.2.0.0/) holds the exact files from the base download.

- Release source (rdc-usb-windows) is commit `41eaac0ea6925ef347797010833827f9595f0357`.
- Release scope is `noboot`.
- rdc-usb-core (xHCI) is pinned at `adb32626c63e4b7c5190c99cb3a8dc45a84fabad`.
- rdc-usb-core (EHCI) is pinned at `adb32626c63e4b7c5190c99cb3a8dc45a84fabad`.
- rdc-usb-function-drivers is pinned at `128bd260b9fc5a5b228a6a9a4953b693b8f7afd0`.

GATES ACCEPTED WITH EXCEPTIONS.

The guest gates ran on the signed download (SHA-256 `0c7e390cb2b7f9065670bba3596a18dca7fd073e5f9849e79008601267284480`) and, for the legs not run again, on the first signed download of this release, as follows. The first signed cut, at commit `11e6ea483cb5dbf5c22c531f4d6d02557eebe0ca` (download SHA-256 `9ca0240a42f425b015c1309cb9135b3bbd8ee6cf1947bab14b329751b7d8f8ef`), was withdrawn before release for two Setup defects found by its gates. On Windows 98 SE and ME, every upgrade over xHCI98 (the x98-98se and x98-me legs) stopped at the first start after Setup: the finishing program read the device list before any part of Setup had made it, and on 98 SE and ME that write cleared the first 5948 bytes of memory (design record 0282). On Windows XP, the upgrade over 0.1.9.0 with a serial adapter (xp-upg) left the serial port without a driver at the final start: Windows did not read the serial port INF again when Setup staged it in a driver-store slot that had held another INF. Both were fixed (commits `bc8f81326`, `2025fd1d2`, `41eaac0ea`), the full build gate passed at the release commit, and the cut was made again from it. The driver images, INFs and the other files of this download are byte-identical to those of the first signed download apart from build stamps and signatures; only the Setup programs, the Tree, the quality tool, the 64-bit mark service and SHA256.TXT changed. On this download the upgrade legs x98-98se-present, x98-98se-late, x98-me-present, x98-me-late, x98-2000-present, x98-xp-present, x98-7x64-present, x98-10x64-present and xp-upg passed every check; me-upg passed with the recorded Windows ME shutdown stall of issue 0031 in its baseline start; on Windows 2000, XP, 7 x64 and 10 x64 the finishing program renamed the controller from its xHCI98 name to its RDC name. The upgrade leg 98se-upg failed its leftover check in its first run: the uninstall removed the serial port child and deleted `rdcusrpd.vxd`, then Windows 98 SE did not switch off within the rig's limit and the rig cut the power before Windows had finished shutting down; two further runs passed every check. The install leg 98se-uas and the Windows 95 RTM leg (Setup, devices, uninstall) passed. The install leg me is recorded by maintainer exception: in a single run it stopped at the desktop with a busy pointer on its fourth start, after a clean switch-off at the end of the third; no RDC Setup program runs at that start, the drivers are byte-identical to those of the first signed download, whose me install passed that start, and no capture of the stopped guest was possible; further runs were started as follow-up evidence. The other legs of the stress, upgrade and install suites ran on the first signed download, whose drivers this download carries unchanged, and their results stand for this download.

Windows x64 signing certificate thumbprint `72631CD4C2BBFE8D2B9DC2128ED4F7147C363C55`.

| Download | Bytes | SHA-256 |
|---|---:|---|
| `rdc-usb-windows-0.2.0.0.zip` | 14586126 | `0c7e390cb2b7f9065670bba3596a18dca7fd073e5f9849e79008601267284480` |
| `rdc-usb-f6-2kxp-x86-0.2.0.0.img` | 1474560 | `f6514a61c7e34b7b9a32d530409a7ba616751776e94286dfff39b4b52f51f15a` |
| `rdc-usb-f6-2kxp-x64-0.2.0.0.img` | 1474560 | `e972164daf0d20140f00da94b8c07e2703ca0f85194318170eb90bd42e36fad7` |

Compared with snapshot 0.1.9.0: 14 unchanged, 3 added, 0 removed, 171 changed.

| Path | Bytes | SHA-256 |
|---|---:|---|
| `95/RDCUPFW.VXD` | 13469 | `76317782d8ef539e64a38659bc076dd175d59a1c6a762b6cf1827ac31a372ac4` |
| `95/cm/rdcucm.sys` | 705499 | `118debc6cc805eee303ebf7144a5966b5e6d6183c5cd29d8317615c9ebe1a8c7` |
| `95/cm/rdcucmw.inf` | 9812 | `eff8c31f5915956097a652664351878f92b8805dae2653f2a60d5aa78161a3c5` |
| `95/cm/tbnet/rdcun95.inf` | 1107 | `ced0b1d4ae9d506072ed205f6637384ca13389c4e2bc3693bf1f94032513cd53` |
| `95/cm/tbnet/rdcun95.sys` | 16896 | `9341ceaab36c492f55b199ee7121cb13c37ed84d21e345b07f69fbf44f9edf1b` |
| `95/rdcuehci.sys` | 279677 | `0c38a33a703948fcbcf55f762311e6084e502d198fc4b948b90f69305f4cfc19` |
| `95/rdcuehcw.inf` | 7620 | `8e1031f35d1a85dc162026b7c2187b0ff2bbbec1ce20cb960716e753fd5e9cd5` |
| `95/rdcumsc.sys` | 253888 | `31e7f69df0ad00b1ca917ec05c5560dafcce316f54300b84833b904c0a9c7748` |
| `95/rdcumscw.inf` | 4744 | `13a1613699d3b00834370d1e7b5a14f98c40a576b48d1b9d831f8b900295a850` |
| `95/rdcumsio.pdr` | 15251 | `81d3d27c0841adca639277e8ad6d250dbdf3781388368ae67eb6ec683d7f6c3c` |
| `95/rdcumsiw.inf` | 1114 | `1fef53c0487af4648ebc15c430e03cfbe53b0e110724a135767bb5afa66d60f3` |
| `95/rdcupg.dll` | 8544 | `f87bc68fa3e044ce7a84229ee189c327a8ff30c81e0770b26274ff82e3689f3f` |
| `95/rdcuusbd.sys` | 7168 | `0249aba9dfaf4b4ffccd4e339bd911c73976a54aa3737fa4e28208e66a98b0a0` |
| `95/rdcuxhci.sys` | 641501 | `de77029c8fb4a48dc0fca1d3581b2ddad9d629e33c1d3ca433da00c0092f3c47` |
| `95/rdcuxhcw.inf` | 26748 | `82dea8fcbca1aabb642ff888a175b0e3832f284b3c82da162490c0c47cb690f1` |
| `98-me/RDCUMSBT.TXT` | 392 | `58fab397b3c0ea0a321622dbc2f50f2c741e90c18a000132584a989eb94a76cf` |
| `98-me/cm/RDCUPFW.VXD` | 13469 | `76317782d8ef539e64a38659bc076dd175d59a1c6a762b6cf1827ac31a372ac4` |
| `98-me/cm/rdcucm.inf` | 17593 | `d70f74e914bc087b261968c68eb518d1eb14dee33c0c3e78ae3b362e3864bfb5` |
| `98-me/cm/rdcucm.sys` | 705499 | `118debc6cc805eee303ebf7144a5966b5e6d6183c5cd29d8317615c9ebe1a8c7` |
| `98-me/cm/tbnet/rdcunet.inf` | 5624 | `e6f3dbd3c1cc22ca14e64e23e5a3e04f1152bb55a7780ca15bced43df698adcc` |
| `98-me/cm/tbnet/rdcunet.sys` | 23212 | `698d5b15c80696f27e121104856e73e81ca3189e912db64ba587adde222b51ff` |
| `98-me/fe/rdcuxhci.inf` | 48958 | `a509421b66cc712472721658e7dfd75e42d71b396077703fac26f5c420cc3859` |
| `98-me/rdcuas.inf` | 5968 | `610f0563dc06363ff6c3d12837fb4a58111d785abc33f7f6fccf84e1ca2a6bc8` |
| `98-me/rdcuas.sys` | 195296 | `6db84d2d09e3095927067ce67978f1a03038a1401f28c4c5441c975822466312` |
| `98-me/rdcuasio.inf` | 2089 | `78191151c4e10c9bce3a3add105a4e3b9996deaf62d56b07f71411f90b195604` |
| `98-me/rdcuasio.pdr` | 7849 | `54ed181662c1729c9b72ca6a65393d3dc6ee0de4e4e0f70362af657f2ef5e21d` |
| `98-me/rdcuehci.inf` | 7527 | `f4d70863181b3c66879ee562762746315e287aaf4a115c3ee3d33a305ee0e85d` |
| `98-me/rdcuehci.sys` | 279677 | `0c38a33a703948fcbcf55f762311e6084e502d198fc4b948b90f69305f4cfc19` |
| `98-me/rdcumsc.inf` | 3899 | `5fe177b68221ba683ff5dfea879fa8c5a493f756083319fe5dd9a1fca23c9f07` |
| `98-me/rdcumsc.sys` | 253888 | `ec11595ea86f320576d373e7263876b8d6adeb7c3011f5f8465f27e448eeb7c9` |
| `98-me/rdcumsio.inf` | 2004 | `b316cbe732e1f315b975df0a1c3af26c322ec32ea0bb02feae663fde009cfaac` |
| `98-me/rdcumsio.pdr` | 15251 | `81d3d27c0841adca639277e8ad6d250dbdf3781388368ae67eb6ec683d7f6c3c` |
| `98-me/rdcuxhci.inf` | 49443 | `2b3125e39ad5bd8a9514b127e42d2e5ca57e3f7446db8f96ce7d6261f73ae3fe` |
| `98-me/rdcuxhci.sys` | 641501 | `de77029c8fb4a48dc0fca1d3581b2ddad9d629e33c1d3ca433da00c0092f3c47` |
| `INSTALL.BAT` | 5077 | `19c99f898903497b43707fc8ef01c0107eaf6d86f8143acb486a83fe45525e61` |
| `INTEGRATE.TXT` | 11675 | `3afd0d088640965fe83da7d8fa2cbde72375260d20ef4786ee194d2263e0c918` |
| `LICENSE` | 18431 | `189b1af95d661151e054cea10c91b3d754e4de4d3fecfb074c1fb29476f7167b` |
| `LICENSE-docs.md` | 2752 | `0d80b1bc69363ea26a544b8f0b0d46539b90ffbd50894b098358381ee59968a1` |
| `SETTINGS.TXT` | 37560 | `61bf52bdb3574e12e16bd710dde675d38e4ed0eb925be109f0cd3e00a3d89b99` |
| `SETUP.EXE` | 78336 | `cdcbe6606690e6c1e9dd840633fb11493d250ee79c526011ad6b1b0d79ccf8cd` |
| `SHA256.TXT` | 17425 | `053c655d37116d7e0266acb8eb9ada65a17c86513c157787e130c500c3df7596` |
| `USBDRV/audio/95/rdcuau95.inf` | 1085 | `a055733172ef58b6cf3ac047e262650ddacc9e3640371d07d54022807baab32d` |
| `USBDRV/audio/95/rdcuaud.sys` | 134848 | `f048eee9e321fe1ec5216753934532f9c1271c46b16319d54702208166879a2c` |
| `USBDRV/audio/98-me/rdcuaud.inf` | 11763 | `e011faef7ba02c82817c457dc63a1b911b97682ed9b4f3a02a492c9171921d71` |
| `USBDRV/audio/98-me/rdcuaud.sys` | 134848 | `7d55e7ba5a0c763c02411f131c91d0f955b7cdccb7519da629106ad1b4fdf88b` |
| `USBDRV/audio/nt-x64/rdcuaud.cat` | 2377 | `779d0fce3e320c9f343c7382a45f47af0912c9c8b16e1f205009dc447c5f5403` |
| `USBDRV/audio/nt-x64/rdcuaud.inf` | 11763 | `e011faef7ba02c82817c457dc63a1b911b97682ed9b4f3a02a492c9171921d71` |
| `USBDRV/audio/nt-x64/rdcuaud.sys` | 173128 | `4cc2db88c99af0a7439a5c8c08c197622f08f5321a409ed74900bcd6f018ee15` |
| `USBDRV/audio/nt-x86/rdcuaud.inf` | 11763 | `e011faef7ba02c82817c457dc63a1b911b97682ed9b4f3a02a492c9171921d71` |
| `USBDRV/audio/nt-x86/rdcuaud.sys` | 134848 | `7d55e7ba5a0c763c02411f131c91d0f955b7cdccb7519da629106ad1b4fdf88b` |
| `USBDRV/audio/nt3-4/rdcuaud.sys` | 134848 | `f048eee9e321fe1ec5216753934532f9c1271c46b16319d54702208166879a2c` |
| `USBDRV/audio/nt3-4/rdcuauwn.inf` | 1074 | `85855522924e7fafa5ff3520d09efa597069add969a51e41c14ba04f9218667b` |
| `USBDRV/cdc/nt-x64/rdcucdc.inf` | 9625 | `bbadbbf3eaa9ff69bdd60473bd3957798bea62ed244f97b7d1ed3f5226b62bf0` |
| `USBDRV/cdc/nt-x86/rdcucdc.inf` | 9625 | `bbadbbf3eaa9ff69bdd60473bd3957798bea62ed244f97b7d1ed3f5226b62bf0` |
| `USBDRV/cdc/nt-x86/rdcucdcm.inf` | 8450 | `45a9027122338cefb2d37d4fd870e3572720ca49993355ed9b35ff2ae5edaa3e` |
| `USBDRV/floppy/98-me/rdcuflp9.inf` | 1332 | `87251df6443b9cb94de15eadb26b720d2df1aef844a4a9affa3b2f201ad1c683` |
| `USBDRV/floppy/98-me/rdcuflpm.inf` | 1240 | `5cf695ef7f0d28c3707732d1277e6b0964fe5921bcfe3277a60bbbb2e09b1400` |
| `USBDRV/gamepad/98-me/rdcupad.sys` | 27136 | `a0af4c1ac0f9640efea8bd5cc9fa235fb586fd12c0512bee6d6a0d77f2991fdd` |
| `USBDRV/gamepad/98-me/rdcupad9.inf` | 11079 | `2ca0b9c3a3fd27e81805667bd736e8f6d639d1d406f4b0c5c9ed11a3c8f8b7e4` |
| `USBDRV/gamepad/nt-x64/rdcupad.cat` | 2379 | `578fd414d21383a61d509e430acd1aa3ffba4bea0c9e77875e418e7b275474b7` |
| `USBDRV/gamepad/nt-x64/rdcupad.sys` | 36936 | `db4c7a35fd63ebe56e30e5a5a229feadf21cb7e665f9d4d9c8c7acc9e5973350` |
| `USBDRV/gamepad/nt-x64/rdcupadx.inf` | 7889 | `db931cf0b0997a3406dad41026513dd796e4139215d9b250aff4817d50594ab3` |
| `USBDRV/gamepad/nt-x86/rdcupad.sys` | 27136 | `a0af4c1ac0f9640efea8bd5cc9fa235fb586fd12c0512bee6d6a0d77f2991fdd` |
| `USBDRV/gamepad/nt-x86/rdcupad2.inf` | 11063 | `f8cdc9d7b5c9d92e2763682d055d2a226c8bc216abe7b50ff2a2e5a91ae58c2d` |
| `USBDRV/gamepad/nt-x86/rdcupadx.inf` | 7889 | `db931cf0b0997a3406dad41026513dd796e4139215d9b250aff4817d50594ab3` |
| `USBDRV/hid/95/hidclass.sys` | 56736 | `cb23cb3a884f4d13e89307bb7c977597e02cabce3b96f6b7310d9a5f01633234` |
| `USBDRV/hid/95/rdcuhdu.inf` | 3624 | `94cae853d423b29bf1817ba2125cfb705227d29aeb461b2dd8f9d8f532811186` |
| `USBDRV/hid/95/rdcuhdu.sys` | 56800 | `2ffc8b1f5df75390c8c3a4eea2e287aae99a32c7ada79374bf9877acc2b2a351` |
| `USBDRV/hid/nt3-4/hidclass.sys` | 56736 | `cb23cb3a884f4d13e89307bb7c977597e02cabce3b96f6b7310d9a5f01633234` |
| `USBDRV/hid/nt3-4/rdcuhdu.inf` | 3624 | `94cae853d423b29bf1817ba2125cfb705227d29aeb461b2dd8f9d8f532811186` |
| `USBDRV/hid/nt3-4/rdcuhdu.sys` | 56800 | `2ffc8b1f5df75390c8c3a4eea2e287aae99a32c7ada79374bf9877acc2b2a351` |
| `USBDRV/midi/95/rdcumd95.inf` | 642 | `74e9c236ad49e146b3bab9fade6e2f71c4109c96a6433484469f2d376ced212b` |
| `USBDRV/midi/95/rdcumidi.sys` | 58944 | `389e48dc8430584e2885424a5792dc30b86ba27dab19746799bcf08d9ad3646d` |
| `USBDRV/midi/98-me/rdcumidi.inf` | 5356 | `b06503725db763c5431463c1a91f10a42075f8b4b3a0aad3f844ccbe15c453aa` |
| `USBDRV/midi/98-me/rdcumidi.sys` | 58944 | `81d4b7002607a638c6f25bb96358855e68e8013f979e93c4d19f27e7f9cbf059` |
| `USBDRV/midi/nt-x64/rdcumidi.cat` | 2381 | `95c73bcbc0cfc3a9c1a03b2a714c2f78d4fe7d587a9342bbb75f22c280f5772a` |
| `USBDRV/midi/nt-x64/rdcumidi.inf` | 5356 | `b06503725db763c5431463c1a91f10a42075f8b4b3a0aad3f844ccbe15c453aa` |
| `USBDRV/midi/nt-x64/rdcumidi.sys` | 71752 | `7c0326e79644ed2b8f180bab588dddaf97c4b12b5f2769dcfb0166b8f58a0ae9` |
| `USBDRV/midi/nt-x86/rdcumidi.inf` | 5356 | `b06503725db763c5431463c1a91f10a42075f8b4b3a0aad3f844ccbe15c453aa` |
| `USBDRV/midi/nt-x86/rdcumidi.sys` | 58944 | `81d4b7002607a638c6f25bb96358855e68e8013f979e93c4d19f27e7f9cbf059` |
| `USBDRV/midi/nt3-4/rdcumdwn.inf` | 686 | `6dd60b4ccda7773d7338a23948f8807971cf6f6e26639b4a64a77fa88b0d1d72` |
| `USBDRV/midi/nt3-4/rdcumidi.sys` | 58944 | `389e48dc8430584e2885424a5792dc30b86ba27dab19746799bcf08d9ad3646d` |
| `USBDRV/network/nt-x64/rdcurnds.inf` | 2873 | `13ef94a5dc02e8d6d5d087104836960a2d3970ec88385d89f67f00b82f1b3fc6` |
| `USBDRV/network/nt-x86/rdcurnds.inf` | 2873 | `13ef94a5dc02e8d6d5d087104836960a2d3970ec88385d89f67f00b82f1b3fc6` |
| `USBDRV/printer/95/rdcuprmn.dll` | 28672 | `785cb5d86032fa6c074b78bfbb0d750cdf58ea30a3477a1333f3a7555a029f71` |
| `USBDRV/printer/95/rdcuprn.sys` | 48000 | `1ad7f7063bbc404244ec6100fae052e8c67cfa7c88fbc2a0d97d161b94149725` |
| `USBDRV/printer/95/rdcuprnw.inf` | 1348 | `943f5af6d13f81a8b3b70ef41f8e92b2dc8830e26d0905ffc34daa7d624ca0ae` |
| `USBDRV/printer/98-me/rdcuprmn.dll` | 28672 | `2e69584739b7172e8bfe337c35a9b159a0395b2cfa3dda9772e9bd6fe626ab04` |
| `USBDRV/printer/98-me/rdcuprn.inf` | 2655 | `8029e17dd462b44a2be701c2a02be209c968909718fc9c6143114fb400ac1a69` |
| `USBDRV/printer/98-me/rdcuprn.sys` | 48000 | `6d034e57e9be23d5b77ebe6eba5f02a58829684214539a89557a74f8ab5901ec` |
| `USBDRV/printer/98-me/rdcuprnm.inf` | 1114 | `2c1d8379d446c3b3083a7d4f80fced6a09ce7cc9ab5a813ad6a5b885c5d00899` |
| `USBDRV/printer/nt3-4/rdcuprmn.dll` | 28672 | `785cb5d86032fa6c074b78bfbb0d750cdf58ea30a3477a1333f3a7555a029f71` |
| `USBDRV/printer/nt3-4/rdcuprn.sys` | 48000 | `1ad7f7063bbc404244ec6100fae052e8c67cfa7c88fbc2a0d97d161b94149725` |
| `USBDRV/printer/nt3-4/rdcuprnw.inf` | 1348 | `943f5af6d13f81a8b3b70ef41f8e92b2dc8830e26d0905ffc34daa7d624ca0ae` |
| `USBDRV/ptp/98-me/rdcuptpm.inf` | 1965 | `0200bf4959a449b76cc0793a08fe6393f6173f4a977570d2322c5c2c84383367` |
| `USBDRV/rdc-usb-function-drivers.cer` | 936 | `f1184b06ba9b03804bcb20a1df0a4519831e3a20f03524665face9be7fdd1904` |
| `USBDRV/serial/95/rdcuser.sys` | 119232 | `9d025c64cf1b104632c2f1577e2cd4fcdb0f05088d3c5ceb292d66dbc553597f` |
| `USBDRV/serial/95/rdcuserw.inf` | 10152 | `edeaf1a1d1f05a3fa6af5aa3456e91ddb84db68a87a86359c61c1d3528fbbf07` |
| `USBDRV/serial/95/rdcusrpd.vxd` | 6821 | `2c12136d9f3ce7e1078610a3a3ad98d7b79068bf69dd92b21c501830de836d6c` |
| `USBDRV/serial/98-me/rdcuser.sys` | 119232 | `b64edec69587c82f70aacd36116b658de575368fdf87889233f2ac16f515a729` |
| `USBDRV/serial/98-me/rdcuser9.inf` | 15072 | `ffa8f841b358eb3e926892f3b427d1851a8993d076d7dfaefb6834ed347b0695` |
| `USBDRV/serial/98-me/rdcusrpd.vxd` | 6821 | `2c12136d9f3ce7e1078610a3a3ad98d7b79068bf69dd92b21c501830de836d6c` |
| `USBDRV/serial/nt-x86/rdcuser.sys` | 119232 | `b64edec69587c82f70aacd36116b658de575368fdf87889233f2ac16f515a729` |
| `USBDRV/serial/nt-x86/rdcuser2.inf` | 2795 | `f1aaf723ef68040eb7deadc220aec9b0ed69b552c5b21582a15f69bd3e6b0ee2` |
| `USBDRV/serial/nt-x86/rdcuserc.inf` | 1145 | `c2b38a7127edcf6bd0c106658ff36ba73e829e305c706d942080e7d6bb31f40e` |
| `USBDRV/serial/nt3-4/rdcuser.sys` | 119232 | `9d025c64cf1b104632c2f1577e2cd4fcdb0f05088d3c5ceb292d66dbc553597f` |
| `USBDRV/serial/nt3-4/rdcuserw.inf` | 10200 | `f671d2e12aac1bbe44e5cf1de28922c4395f997905eda2e428e550e2f928ba6c` |
| `USBDRV/storage/98-me/rdcumsc.sys` | 253888 | `ec11595ea86f320576d373e7263876b8d6adeb7c3011f5f8465f27e448eeb7c9` |
| `USBDRV/storage/98-me/rdcurtsm.inf` | 2692 | `be0a88095aee7718a16ebbd1babfd1ecb1a3c3a79726408e9a7bf594063a9abc` |
| `USBDRV/test/uac1/98-me/README.TXT` | 1330 | `7a6ee9402a5f10010a28c92a88599a5fd7bb9ec3bf2fbb9151b38134553f006c` |
| `USBDRV/test/uac1/98-me/rdcuuac1.inf` | 4085 | `e44c0cc575b1ae66f8183761f703893b0f94297a26fa2b35c66ae1e74104ae57` |
| `USBDRV/test/uac1/98-me/rdcuuac1.sys` | 68928 | `7ddd7a5e607d8f7d57d6f2b0322bc648e31743dc9d5550b0a8b1499d62c22be0` |
| `USBDRV/video/98-me/rdcucam.exe` | 28672 | `20417c1731d29d1a77ed72f42af42837e416c367e716a5887dcc71221ded2665` |
| `USBDRV/video/98-me/rdcuvdu.inf` | 4464 | `ca54e264396860b0036e17201de5bd87c0781c0add137026fc53c38ddab58fd0` |
| `USBDRV/video/98-me/rdcuvdu.sys` | 62208 | `fee3fa2992601899d6f53ff897a40c9e0c2a0705dfbe245df969bce5fa9c5050` |
| `USBDRV/video/nt-x86/rdcucam.exe` | 28672 | `20417c1731d29d1a77ed72f42af42837e416c367e716a5887dcc71221ded2665` |
| `USBDRV/video/nt-x86/rdcuvdu.inf` | 4464 | `ca54e264396860b0036e17201de5bd87c0781c0add137026fc53c38ddab58fd0` |
| `USBDRV/video/nt-x86/rdcuvdu.sys` | 62208 | `fee3fa2992601899d6f53ff897a40c9e0c2a0705dfbe245df969bce5fa9c5050` |
| `nt-x64/cm/rdcucm.cat` | 2358 | `f2cd2f018965114ecf52b43759fd129a78fa141f8fb9fb848d345ff7287f5f60` |
| `nt-x64/cm/rdcucm.inf` | 13286 | `dde0d91ffda232c6d245a261fee57c90f1a4e1dbbd14786c438fce0b2ca4db8e` |
| `nt-x64/cm/rdcucm.sys` | 727096 | `bfe3ad69293968777ac41cbeb84a3926635e0ab46492f87934c08daa2fa4d5ff` |
| `nt-x64/cm/rdcucmf.cat` | 2360 | `2511adb7b2e5c2bf2c0f7ddd89f69a8d26746edebc547ffaaf95f8af1555253e` |
| `nt-x64/cm/rdcucmf.inx` | 10499 | `7f0a1d4e1eda559941b2210d51f1cd7b551094f303d8ed5c7b94aa18fd88b12d` |
| `nt-x64/cm/tbnet/rdcunet.cat` | 2694 | `076a982f48ca81a125bb58991eefa1663f55602ec18b4c014686e97c448304c2` |
| `nt-x64/cm/tbnet/rdcunet.inf` | 3679 | `d83fd9294d00324e0978cb1b807cd596d49471dd45420ec571225b4b6ef5bf4a` |
| `nt-x64/cm/tbnet/rdcunet.sys` | 25144 | `5fb64b821973c584541b35313d078db1f46af1439b13e45b1f612aac1e6672e6` |
| `nt-x64/cm/tbnet/rdcunet6.sys` | 25144 | `45cacef4e8a98e24c76c6559c3a4ef9a7350756115b6c6b0d8dbb05989983c0f` |
| `nt-x64/rdcuas.cat` | 2373 | `9c276866b53bd02896d4e9163742e4f4c694a5971c7843ece113763a83307099` |
| `nt-x64/rdcuas.inf` | 5968 | `610f0563dc06363ff6c3d12837fb4a58111d785abc33f7f6fccf84e1ca2a6bc8` |
| `nt-x64/rdcuas.sys` | 144968 | `47fa6a6168a07aca51e4bc59137363a5d4e6fd2905f334a5cc99ab66322be465` |
| `nt-x64/rdcuflpn.inf` | 1291 | `9ac389c173d370d6b475f0d56e66f05e08149b8fc2700672d9fb237aa54417e3` |
| `nt-x64/rdcutest.cer` | 926 | `c7b3709529cb8defea354bed49969bb1df6928ad1e128662eb40e70c262b0fff` |
| `nt-x64/rdcuxhci.cat` | 2366 | `4afa1ca381b934662c4aaecc431096c4450fc4f469ea34d327d9dfdd14373bd1` |
| `nt-x64/rdcuxhci.inf` | 12611 | `7e68059f55dc573006f5bca3a9704edc788062c6887232bbe6ae9363d0d6e9d9` |
| `nt-x64/rdcuxhci.sys` | 724024 | `65f5c01e63df10525038d2488d24ea897a206f7dd87c535f2aa02da56b75d89e` |
| `nt-x64/txtsetup.oem` | 2648 | `c009333a8b332d229daf2080389d8c8770e8829f58025689df910424ec59feac` |
| `nt-x86/cm/RDCUPFW.SYS` | 13564 | `9f03be084d5c0d69c9bb6812ec91437449322bbaf7f0ef8465d9dfe140886101` |
| `nt-x86/cm/rdcucm.inf` | 17593 | `d70f74e914bc087b261968c68eb518d1eb14dee33c0c3e78ae3b362e3864bfb5` |
| `nt-x86/cm/rdcucm.sys` | 705499 | `118debc6cc805eee303ebf7144a5966b5e6d6183c5cd29d8317615c9ebe1a8c7` |
| `nt-x86/cm/rdcucmf.inx` | 11569 | `65c2c16df88abc1d471f92ab56f690e962274c939fb150b5640ebc4046b860e8` |
| `nt-x86/cm/rdcuhlpr.sys` | 6912 | `e19263356dcaf204d391e91653a3b317e10a46024ef43278d857b5a6a455060f` |
| `nt-x86/cm/tbnet/rdcunet.inf` | 5624 | `e6f3dbd3c1cc22ca14e64e23e5a3e04f1152bb55a7780ca15bced43df698adcc` |
| `nt-x86/cm/tbnet/rdcunet.sys` | 23212 | `698d5b15c80696f27e121104856e73e81ca3189e912db64ba587adde222b51ff` |
| `nt-x86/cm/tbnet/rdcunet6.sys` | 18432 | `2d83e1537f41d8840142bd09a02ca79f307ea2e8756374f6b0c38d95410d4142` |
| `nt-x86/rdcuas.inf` | 5968 | `610f0563dc06363ff6c3d12837fb4a58111d785abc33f7f6fccf84e1ca2a6bc8` |
| `nt-x86/rdcuas.sys` | 195296 | `6db84d2d09e3095927067ce67978f1a03038a1401f28c4c5441c975822466312` |
| `nt-x86/rdcuehci.inf` | 7527 | `f4d70863181b3c66879ee562762746315e287aaf4a115c3ee3d33a305ee0e85d` |
| `nt-x86/rdcuehci.sys` | 279677 | `0c38a33a703948fcbcf55f762311e6084e502d198fc4b948b90f69305f4cfc19` |
| `nt-x86/rdcuflpn.inf` | 1291 | `9ac389c173d370d6b475f0d56e66f05e08149b8fc2700672d9fb237aa54417e3` |
| `nt-x86/rdcuhlpr.sys` | 6912 | `e19263356dcaf204d391e91653a3b317e10a46024ef43278d857b5a6a455060f` |
| `nt-x86/rdcuxhci.inf` | 49443 | `2b3125e39ad5bd8a9514b127e42d2e5ca57e3f7446db8f96ce7d6261f73ae3fe` |
| `nt-x86/rdcuxhci.sys` | 641501 | `de77029c8fb4a48dc0fca1d3581b2ddad9d629e33c1d3ca433da00c0092f3c47` |
| `nt-x86/txtsetup.oem` | 7275 | `1a67558cb5bd44270f57dfbe8ab084340251e6e94d19346bc276000757eea410` |
| `nt3-4/cm/rdcucm.sys` | 705499 | `118debc6cc805eee303ebf7144a5966b5e6d6183c5cd29d8317615c9ebe1a8c7` |
| `nt3-4/cm/rdcucmf.inx` | 11569 | `65c2c16df88abc1d471f92ab56f690e962274c939fb150b5640ebc4046b860e8` |
| `nt3-4/cm/rdcucmw.inf` | 9812 | `eff8c31f5915956097a652664351878f92b8805dae2653f2a60d5aa78161a3c5` |
| `nt3-4/cm/tbnet/nt31/oemsetup.inf` | 15025 | `3f16dc43e83e979167933b2c9a43cf4d65949fb220a44e993b6d27350bb479b9` |
| `nt3-4/cm/tbnet/nt31/rdcun31.sys` | 19580 | `006b4f3eaa721c660b343c443237c4d7dfbed3df6db0665e0995dc49c01aecf1` |
| `nt3-4/cm/tbnet/oemsetup.inf` | 12957 | `1682c5a68c0a65c1de49901ea85af0586dc2eafc21264fd10c07b9c1ac8c4230` |
| `nt3-4/cm/tbnet/rdcunet.sys` | 17920 | `3175787f66c3966d3b2df919a16be2fc95e1e2bdbd57ae490606af2a8e22bd17` |
| `nt3-4/rdcuehci.sys` | 279677 | `0c38a33a703948fcbcf55f762311e6084e502d198fc4b948b90f69305f4cfc19` |
| `nt3-4/rdcuehcw.inf` | 7620 | `8e1031f35d1a85dc162026b7c2187b0ff2bbbec1ce20cb960716e753fd5e9cd5` |
| `nt3-4/rdcumsc.sys` | 253888 | `31e7f69df0ad00b1ca917ec05c5560dafcce316f54300b84833b904c0a9c7748` |
| `nt3-4/rdcumscw.inf` | 4744 | `13a1613699d3b00834370d1e7b5a14f98c40a576b48d1b9d831f8b900295a850` |
| `nt3-4/rdcuusbd.sys` | 7168 | `0249aba9dfaf4b4ffccd4e339bd911c73976a54aa3737fa4e28208e66a98b0a0` |
| `nt3-4/rdcuxhci.sys` | 641501 | `de77029c8fb4a48dc0fca1d3581b2ddad9d629e33c1d3ca433da00c0092f3c47` |
| `nt3-4/rdcuxhcw.inf` | 26748 | `82dea8fcbca1aabb642ff888a175b0e3832f284b3c82da162490c0c47cb690f1` |
| `readme.txt` | 29234 | `56a1180bce6f7589156743cb7850168e76bef842a9aaa97814c2b060917c3b87` |
| `tools/rdcuinst/RDCUDI.EXE` | 19574 | `d67a361b0936bb9bd2dbdd828c799233907573874df1ec4dfca933de50f2a1c2` |
| `tools/rdcuinst/RDCUFIN.EXE` | 700416 | `fa53e8ec0299603127420da637242c29a553dec75c80363efb7f0b91dee53f69` |
| `tools/rdcuinst/RDCUFN64.EXE` | 1076736 | `209094834356bfd2026618f564d9abb6af17e930d2d7e0aa660d7547c26bd7de` |
| `tools/rdcuinst/RDCUIN64.EXE` | 1821696 | `3eea497d427e5c24659f690c0467dc23e3913884a174259d25722c2ad073e69b` |
| `tools/rdcuinst/RDCUINST.EXE` | 1159168 | `6de03297081ea7dd245253492b9692364f4c60f752ce06f067b7564c0bf01b28` |
| `tools/rdcuinst/RDCUSC64.EXE` | 1790464 | `45ce5ebffbcdc82e9cd7877dd5b81d767102b4aedb4f004e12b81b1eb79f2e01` |
| `tools/rdcuinst/RDCUSCR.EXE` | 1137664 | `abc2645122147de8438a2e89bd3500f7a1e13e3df24d4781b219b07ab27023f0` |
| `tools/rdcuinst/RDCUWIZ.EXE` | 1282048 | `bf0cf69276e505528f467490ae0194ad55e256feae4dd717cec9f43c66426cd7` |
| `tools/rdcuinst/RDCUWZ31.EXE` | 1280512 | `8072b38789531e290799131e1618fe9f52b6f111ceca20c98b1a37354dea5bab` |
| `tools/rdcuinst/RDCUWZ64.EXE` | 1963520 | `38afd262aefb1ced8fb6787f3be0e4a9c8714a10163fd9ac07ffcb7271ed119e` |
| `tools/rdcuinst/README.TXT` | 50083 | `aea958f2bfb8755c7f0c7d7510c4cabbd707475e55d956126ae37fad12f6aac2` |
| `tools/rdcumark/RDCUMARK.EXE` | 188416 | `b2429451b0cf1d9ec9be0bb901a7b70906b87076a4c9f8d2800a152e69e5d383` |
| `tools/rdcumark/RDCUMK64.EXE` | 218624 | `93febb2233b78847e9bd7595c11c4ac5ef071a1883fd79e03b50447efec77013` |
| `tools/rdcumark/README.TXT` | 4609 | `88af6632957108941890b8e4fb89ed287a105f9d45aae0fc85e85c63bcb7ddc9` |
| `tools/rdcuqual/QUALREP.BAT` | 3017 | `8494302d3c1076805ea84cdc2302e50826c3627eebdeb9c21753a8da2133bf32` |
| `tools/rdcuqual/RDCUQUAL.EXE` | 178494 | `46ea8c301b5ac28b5fc63ca6b879a132beb167d7f0d7068af39bd0411f6dbcc6` |
| `tools/rdcuqual/RDCUQUAL.TXT` | 41112 | `f49ac0a22994797068b9c54aedfcc251393f74ecc0416aa52b5b6da08ca150c7` |
| `tools/rdcutree/RDCUTR31.EXE` | 848896 | `b3aeab28f5abecaafff7f95559c1c9ae141aece76955e3daf6ca049c383ea935` |
| `tools/rdcutree/RDCUTR32.EXE` | 856064 | `5059f286d9342c125d2e40fe7aab693e2340a9162f137332905ce81317985722` |
| `tools/rdcutree/RDCUTR64.EXE` | 1163776 | `937b6a4dbfbed0882ecfb1ab5a69b72f9ae78bb7b3bedc6dc78fed0a22f4a87e` |
| `tools/rdcutree/README.TXT` | 39517 | `88dd3e1bf06cec37dd2999de1a2e7a93a1ea03f735378a7cde4d9713bd1d6769` |

## Release 0.2.1.0

[releases/0.2.1.0/](0.2.1.0/) holds the exact files from the base download.

- Release source (rdc-usb-windows) is commit `bac588f91215486d120b1ce9c231df546e00a64f`.
- Release scope is `noboot`.
- rdc-usb-core (xHCI) is pinned at `384fe29857b0481a8c11cacc806fd5dfe1df81b3`.
- rdc-usb-core (EHCI) is pinned at `384fe29857b0481a8c11cacc806fd5dfe1df81b3`.
- rdc-usb-function-drivers is pinned at `db1a4ad4148dc651d31402dedc5dcb33316259f4`.

GATES ACCEPTED WITH EXCEPTIONS.

The guest gates ran on the signed download (SHA-256 `2d5a04aff19da561b5ea1873958719b2061878ac086a9c145063ec5e524d72ea`). The Windows ME leg `me-uas` had not passed on it when the release was recorded, and the maintainers released without that pass; three runs on the same download that ended afterwards all passed (emulator readings). Several other legs passed only on a rerun. Windows 95 OSR2 with a USB serial adapter can stop during start-up (issue 0115), as with 0.2.0.0.

Install legs of the download, with every exception and rerun: [docs/testing/release-install-0.2.1.0.md](../docs/testing/release-install-0.2.1.0.md).

Windows x64 signing certificate thumbprint `72631CD4C2BBFE8D2B9DC2128ED4F7147C363C55`.

| Download | Bytes | SHA-256 |
|---|---:|---|
| `rdc-usb-windows-0.2.1.0.zip` | 14760065 | `2d5a04aff19da561b5ea1873958719b2061878ac086a9c145063ec5e524d72ea` |
| `rdc-usb-f6-2kxp-x86-0.2.1.0.img` | 1474560 | `09338d1665a16da3d3728f06bbd65fbcfbc80c66d2b0374af8b4d090ca64a2cf` |
| `rdc-usb-f6-xp-x64-0.2.1.0.img` | 1474560 | `76df2ddb5fef2e7a3ca72130e446a8d8d172cd716b0e1106882cc466f8e008ea` |

Compared with snapshot 0.2.0.0: 14 unchanged, 4 added, 0 removed, 174 changed.

| Path | Bytes | SHA-256 |
|---|---:|---|
| `95/RDCUPFW.VXD` | 13469 | `5699c789e733146cbb41aa23923eb657e01c01ee1357686d1453e70fa2733971` |
| `95/cm/rdcucm.sys` | 705499 | `413fd56b7c24058bcf4bc8d3f7715f6c74475377f543bd1c0a68ec5d80d5b1a2` |
| `95/cm/rdcucmw.inf` | 9812 | `1645418de9e50613e9d059c85f371df823b8fb08acce4c3fa2ef81056424e104` |
| `95/cm/tbnet/rdcun95.inf` | 1107 | `46e2f97aafa91f08519d56c513a521b8965670aadd73f1869d8903d05b57eb62` |
| `95/cm/tbnet/rdcun95.sys` | 16896 | `4cb9f5db6b50ad280b07c4c2e136c45782f9e75bfb6ab17f5d313fe0d3b11159` |
| `95/rdcuehci.sys` | 281101 | `39a537d4564cbccdf31ba490b7199763c4e25a509b32ef70c28692a728f7a210` |
| `95/rdcuehcw.inf` | 7620 | `9e14d320e586540d3b596c538416d9c25ae573e325745820b3d3029f9370706c` |
| `95/rdcumsc.sys` | 260224 | `91ad9bba19ef0bad22d7ec96aabc058949885ec11101e932266fadce1d77db47` |
| `95/rdcumscw.inf` | 4744 | `4ee8a79ca7c8c555093bcfeb837699b7449bd07d45e7801df004539078ae3c63` |
| `95/rdcumsio.pdr` | 15251 | `b63fece66f1a679bddb8c5ec62981489a9ae853df675c491d012de61491d8d18` |
| `95/rdcumsiw.inf` | 1114 | `d891c82ee9ec338fade15161e5ad4df9080b5887de2b79d4aeebe025bf9ca153` |
| `95/rdcupg.dll` | 8544 | `f87bc68fa3e044ce7a84229ee189c327a8ff30c81e0770b26274ff82e3689f3f` |
| `95/rdcuusbd.sys` | 7168 | `6c0c751ca72f2a000e511bab6fe3f6e98545863787a27500b1e62848be52bd71` |
| `95/rdcuxhci.sys` | 644253 | `3351d463feea6affceac69f8b48da37004f04284ed7e0ac147ce29168444be9b` |
| `95/rdcuxhcw.inf` | 26924 | `e2053023bdfc17998214bc305481e323318470fbd9ebf6d1317dee7d4789eac1` |
| `98-me/RDCUMSBT.TXT` | 392 | `6dddb96a80c71cbd374778e11dfbc1a888f1f894d1810d8a6e87e2d7feebe676` |
| `98-me/cm/RDCUPFW.VXD` | 13469 | `5699c789e733146cbb41aa23923eb657e01c01ee1357686d1453e70fa2733971` |
| `98-me/cm/rdcucm.inf` | 17593 | `f80c481839901b71207aef062748806b2c6097334bd68e1224ea2289eb2c202e` |
| `98-me/cm/rdcucm.sys` | 705499 | `413fd56b7c24058bcf4bc8d3f7715f6c74475377f543bd1c0a68ec5d80d5b1a2` |
| `98-me/cm/tbnet/rdcunet.inf` | 5624 | `78887fe871a5c784bd7deb14216fda7b847b4784c1c962e8006fa3b7468dfbc8` |
| `98-me/cm/tbnet/rdcunet.sys` | 23212 | `a6cc120b6a2fc70354b9deae92acb34deaf1fa99e40bc8a18c0a604e17b4aec0` |
| `98-me/fe/rdcuxhci.inf` | 49132 | `cd45ef4e7d73722b8690417c7315cbbcf648653572915c0d297c7d0ddc3f570c` |
| `98-me/rdcuas.inf` | 5968 | `07b13fe261b77b285594d27bee76261c45a9fe3ee34463a30504677824e4b912` |
| `98-me/rdcuas.sys` | 195296 | `d6b6fc71059ae9b139c06eedcc3896af8be1a3c4247144b2ba89abf0b5dfc670` |
| `98-me/rdcuasio.inf` | 2089 | `252603a0b753c4ad2fff2dc3e5471b9a3c093b88aac8f6f27d8bc0c995f28284` |
| `98-me/rdcuasio.pdr` | 7849 | `ede839b20987085aa4e397c69b8e5697a60f59e7ab4a7462bf0834b1beecc222` |
| `98-me/rdcuehci.inf` | 7527 | `26769245dc5a74033be3efa6a140426e63de2a2bc0b1a7595ad97748f5b2696c` |
| `98-me/rdcuehci.sys` | 281101 | `39a537d4564cbccdf31ba490b7199763c4e25a509b32ef70c28692a728f7a210` |
| `98-me/rdcumsc.inf` | 3899 | `0fe152b4362a11cdb8ebba2b8348e7d8ca80cb40667156b51c5ab7e6781920cb` |
| `98-me/rdcumsc.sys` | 260224 | `19e0a3d629fb1a96ca6af310b6bbf737352cccb82923d037a513e3aed293fdf3` |
| `98-me/rdcumsio.inf` | 2004 | `e3dceed218c0387ad7a00a565a0f08663f288dc6012501fb44f5451448a66fae` |
| `98-me/rdcumsio.pdr` | 15251 | `b63fece66f1a679bddb8c5ec62981489a9ae853df675c491d012de61491d8d18` |
| `98-me/rdcuxhci.inf` | 49617 | `e25a10cf4a84546603976d51e337188424810aab756fd05321c272abf34f1b96` |
| `98-me/rdcuxhci.sys` | 644253 | `3351d463feea6affceac69f8b48da37004f04284ed7e0ac147ce29168444be9b` |
| `INSTALL.BAT` | 5077 | `19c99f898903497b43707fc8ef01c0107eaf6d86f8143acb486a83fe45525e61` |
| `INTEGRATE.TXT` | 11675 | `c7a9564ad4f59bae08cd54356431b418a27c413400e017ab53cb6001dd0fcfe3` |
| `LICENSE` | 18431 | `189b1af95d661151e054cea10c91b3d754e4de4d3fecfb074c1fb29476f7167b` |
| `LICENSE-docs.md` | 2752 | `0d80b1bc69363ea26a544b8f0b0d46539b90ffbd50894b098358381ee59968a1` |
| `SETTINGS.TXT` | 38639 | `7002122427aa402ef95da103a1a44357d65641067a1a8654d82f084187895406` |
| `SETUP.EXE` | 78336 | `25c0e76a1887ad5441c98d1b930d4b7834d418049b9c59f050ee04986f279fbf` |
| `SHA256.TXT` | 17827 | `945da873e7ca727c44c346907efb1c0fd611098ab1b453862c01cd7eac707f4f` |
| `USBDRV/audio/95/rdcuau95.inf` | 1085 | `5f19758070bd5cb4220cbae80eb1047d8a35934dc8b2e6c1d81ac5a264e0178f` |
| `USBDRV/audio/95/rdcuaud.sys` | 134848 | `e398ee5f982b96ff4189a4c62d4387c0f15c3c6eaa50e7c64e973b44a0fc4e8f` |
| `USBDRV/audio/98-me/rdcuaud.inf` | 11763 | `ca78bceb30299bf1d225e9254579c138e20156b6846d023f4d8630d61a576b4c` |
| `USBDRV/audio/98-me/rdcuaud.sys` | 134848 | `af7d8069806af515e4c06d35078dd68e9c70dc6c7797f3f174f36b29f6e4757a` |
| `USBDRV/audio/nt-x64/rdcuaud.cat` | 2377 | `787fbd1e2b3bf9ef8243a852b2d9aaa4e469b2a24e849ae8725429faa72a7d3b` |
| `USBDRV/audio/nt-x64/rdcuaud.inf` | 11763 | `ca78bceb30299bf1d225e9254579c138e20156b6846d023f4d8630d61a576b4c` |
| `USBDRV/audio/nt-x64/rdcuaud.sys` | 173128 | `50b24c67fcf50903565fa250ffd5ddae847cc08242cf2e482ab872b9d52e28fe` |
| `USBDRV/audio/nt-x86/rdcuaud.inf` | 11763 | `ca78bceb30299bf1d225e9254579c138e20156b6846d023f4d8630d61a576b4c` |
| `USBDRV/audio/nt-x86/rdcuaud.sys` | 134848 | `af7d8069806af515e4c06d35078dd68e9c70dc6c7797f3f174f36b29f6e4757a` |
| `USBDRV/audio/nt3-4/rdcuaud.sys` | 134848 | `e398ee5f982b96ff4189a4c62d4387c0f15c3c6eaa50e7c64e973b44a0fc4e8f` |
| `USBDRV/audio/nt3-4/rdcuauwn.inf` | 1074 | `49220ce7b8d6fad64791c72ee2eb0eed4730febf46e19d13304fa6a407cf44f7` |
| `USBDRV/cdc/nt-x64/rdcucdc.inf` | 9625 | `5377dc0946afa48590dcc6ddab2c76ca4d243f3646e0f2a1e459b1871272066f` |
| `USBDRV/cdc/nt-x86/rdcucdc.inf` | 9625 | `5377dc0946afa48590dcc6ddab2c76ca4d243f3646e0f2a1e459b1871272066f` |
| `USBDRV/cdc/nt-x86/rdcucdcm.inf` | 8450 | `6c2018d0a285b45536bf73f304ee7e3d186e3496c80d426416031752a59c469a` |
| `USBDRV/floppy/98-me/rdcuflp9.inf` | 1332 | `37872c8afe32607ce0a760128c9fbc4bbb8906b1c7f59f2f2a2ab67ff549b390` |
| `USBDRV/floppy/98-me/rdcuflpm.inf` | 1240 | `9a4392b6769dc0dd0b268b11f84cab59e46530894bfaf8d0c7969f93209cd7d8` |
| `USBDRV/gamepad/98-me/rdcupad.sys` | 27136 | `16d41b68695854cfb10d14193e4f04fb98323a384584bc94a933ab1db1363c9a` |
| `USBDRV/gamepad/98-me/rdcupad9.inf` | 11079 | `0ce7bfa7b6ce8ca5b37a46b822c6523dc1e1195783666c8c357b38b54c3e10d1` |
| `USBDRV/gamepad/nt-x64/rdcupad.cat` | 2379 | `71fbdf2e1227ce3e1531d4c7396be64d02591e3dee863c8a63afa8671b18a8e7` |
| `USBDRV/gamepad/nt-x64/rdcupad.sys` | 36936 | `2061e184d781c5886ffb0d48a96b351e45b59f3a0aa4a338f27aea49a2fb3663` |
| `USBDRV/gamepad/nt-x64/rdcupadx.inf` | 7889 | `3432ae4a92dc0170750b4a390411f29ac2bfd46143b50585ef7bf685cafa33d9` |
| `USBDRV/gamepad/nt-x86/rdcupad.sys` | 27136 | `16d41b68695854cfb10d14193e4f04fb98323a384584bc94a933ab1db1363c9a` |
| `USBDRV/gamepad/nt-x86/rdcupad2.inf` | 11063 | `f3ac6452a08f251c3f79cdebedd81abcb59fdcced6e91b2a653a34da8b0a62bd` |
| `USBDRV/gamepad/nt-x86/rdcupadx.inf` | 7889 | `3432ae4a92dc0170750b4a390411f29ac2bfd46143b50585ef7bf685cafa33d9` |
| `USBDRV/hid/95/hidclass.sys` | 58912 | `b2a6b8647fd4feb3f042e2077a40377e4406bcb9fdeddfc1fbbc58229052932f` |
| `USBDRV/hid/95/rdcuhdu.inf` | 3624 | `b8994fa47839cccddcd255015d7dd77e151cb2d44ae554c8657ba0f1e760d07c` |
| `USBDRV/hid/95/rdcuhdu.sys` | 57088 | `4fe42a47bff68f05043fbc01ebe5b71885cc25b3f0cb1050625b53147371b387` |
| `USBDRV/hid/nt3-4/hidclass.sys` | 58912 | `b2a6b8647fd4feb3f042e2077a40377e4406bcb9fdeddfc1fbbc58229052932f` |
| `USBDRV/hid/nt3-4/rdcuhdu.inf` | 3624 | `b8994fa47839cccddcd255015d7dd77e151cb2d44ae554c8657ba0f1e760d07c` |
| `USBDRV/hid/nt3-4/rdcuhdu.sys` | 57088 | `4fe42a47bff68f05043fbc01ebe5b71885cc25b3f0cb1050625b53147371b387` |
| `USBDRV/midi/95/rdcumd95.inf` | 642 | `54207cae3cbd0572b23a01f011e53524a5db3a2f268a9b9eae193d6bfaeb9f45` |
| `USBDRV/midi/95/rdcumidi.sys` | 58944 | `fd06842c242300db0e4d0dc1ec1ed37c3c03a0afba96bcecefccb43a6f3bf157` |
| `USBDRV/midi/98-me/rdcumidi.inf` | 5356 | `129da5885eea442c868ef7d3f4d1f8cca100555da7ad58299f23381a8d3e42f2` |
| `USBDRV/midi/98-me/rdcumidi.sys` | 58944 | `ac049ecfe14504582a9f034b9a3e86e10dd526179b93396dd993d3d068b667f0` |
| `USBDRV/midi/nt-x64/rdcumidi.cat` | 2381 | `36feec8437af8b2ff8cc976ac9586e1c28a6ec087b268a3a44be8c7bd7864604` |
| `USBDRV/midi/nt-x64/rdcumidi.inf` | 5356 | `129da5885eea442c868ef7d3f4d1f8cca100555da7ad58299f23381a8d3e42f2` |
| `USBDRV/midi/nt-x64/rdcumidi.sys` | 71752 | `6f35fb542ee73ba3467d3102e410ffb613afe273c1bc2f4239b9bf3b600d221c` |
| `USBDRV/midi/nt-x86/rdcumidi.inf` | 5356 | `129da5885eea442c868ef7d3f4d1f8cca100555da7ad58299f23381a8d3e42f2` |
| `USBDRV/midi/nt-x86/rdcumidi.sys` | 58944 | `ac049ecfe14504582a9f034b9a3e86e10dd526179b93396dd993d3d068b667f0` |
| `USBDRV/midi/nt3-4/rdcumdwn.inf` | 686 | `89d2d9e6285fba213c5dc549143980a0ebfe2c83772dca2bc43f3e25868cb2e4` |
| `USBDRV/midi/nt3-4/rdcumidi.sys` | 58944 | `fd06842c242300db0e4d0dc1ec1ed37c3c03a0afba96bcecefccb43a6f3bf157` |
| `USBDRV/network/nt-x64/rdcurnds.inf` | 2873 | `008b534ae8d061587b26e9d201d0352dcfdac2c6426828f3b1d12e8d605357bc` |
| `USBDRV/network/nt-x86/rdcurnds.inf` | 2873 | `008b534ae8d061587b26e9d201d0352dcfdac2c6426828f3b1d12e8d605357bc` |
| `USBDRV/printer/95/rdcuprmn.dll` | 28672 | `02ca2b07118aa451d7c9e018ace5dbc6648b486bfe778b02bdee470cfe86437d` |
| `USBDRV/printer/95/rdcuprn.sys` | 48000 | `ebe4910b482f6dd1793034d196f564441c8d5d5a3c713efa9df50833ff6bb02c` |
| `USBDRV/printer/95/rdcuprnw.inf` | 1348 | `1e55233bfc94d2fc06931d0da85d946f7f4d6212ba31a278306afcb6fac27d91` |
| `USBDRV/printer/98-me/rdcuprmn.dll` | 28672 | `fe9caf6d3e7079aee94c417c4857997bbc30072d8d70aa3386ba594cf4a294a1` |
| `USBDRV/printer/98-me/rdcuprn.inf` | 2655 | `b1df8c358ec6a14bfe2e2dd1d15b24bda96b7ee1e78ab9fdcc19a85a603cc060` |
| `USBDRV/printer/98-me/rdcuprn.sys` | 48000 | `066d19388b72aa6542a40c398f9a96cd348d8667d98fedaa83d9f19acfef33c3` |
| `USBDRV/printer/98-me/rdcuprnm.inf` | 1114 | `40d9fc1f1b254fc4de87e060032b46942e8b94a38c5ee29e3738f344337cb83b` |
| `USBDRV/printer/nt3-4/rdcuprmn.dll` | 28672 | `02ca2b07118aa451d7c9e018ace5dbc6648b486bfe778b02bdee470cfe86437d` |
| `USBDRV/printer/nt3-4/rdcuprn.sys` | 48000 | `ebe4910b482f6dd1793034d196f564441c8d5d5a3c713efa9df50833ff6bb02c` |
| `USBDRV/printer/nt3-4/rdcuprnw.inf` | 1348 | `1e55233bfc94d2fc06931d0da85d946f7f4d6212ba31a278306afcb6fac27d91` |
| `USBDRV/ptp/98-me/rdcuptpm.inf` | 1965 | `056c68efa6e560486690058d03faed49eae2abe40d07d8234d001ff8d145c08f` |
| `USBDRV/rdc-usb-function-drivers.cer` | 936 | `f1184b06ba9b03804bcb20a1df0a4519831e3a20f03524665face9be7fdd1904` |
| `USBDRV/serial/95/rdcuser.sys` | 127840 | `6d0f62ef0dee02c362d636cb7a7f0974eca840e0b239b39d62d25d3703641559` |
| `USBDRV/serial/95/rdcuserw.inf` | 10152 | `70a37cb0b4fd7453ed8d9483aed663012e9601e1ab168d472a132fcf8646445b` |
| `USBDRV/serial/95/rdcusrpd.vxd` | 6821 | `56afa1841e206e58e07e2f06290fb75314db85f62718d4b1445412b5e569d127` |
| `USBDRV/serial/98-me/rdcuser.sys` | 127840 | `2cbd081f5d6ab7fff6c6a8861110422114239c7d347e34eab37607ec9dae89b9` |
| `USBDRV/serial/98-me/rdcuser9.inf` | 15072 | `405e02179bd133c358434dc2bc0add42c6637bf425b3dfcfab884ea225ab801a` |
| `USBDRV/serial/98-me/rdcusrpd.vxd` | 6821 | `56afa1841e206e58e07e2f06290fb75314db85f62718d4b1445412b5e569d127` |
| `USBDRV/serial/nt-x64/rdcuser.cat` | 2703 | `ad0bfcc8a468b34e1e1fa4160266ed28102827833d2230853f88ca22bfb9a202` |
| `USBDRV/serial/nt-x64/rdcuser.sys` | 142920 | `7df0137ce3529c1154b17fd576035c08e6743c6d7af32dd6b8070c425bc5c1d1` |
| `USBDRV/serial/nt-x64/rdcuser2.inf` | 3404 | `8ac59dc1d5cdffe07623d06d7dc476cd2f91dd8877a727e8e476629d5458d55e` |
| `USBDRV/serial/nt-x64/rdcuserc.inf` | 1602 | `6b7277074f8b5cf64ad6b148402f8cc83744a9ddb1a1583d738acaf18a15429b` |
| `USBDRV/serial/nt-x86/rdcuser.sys` | 127840 | `2cbd081f5d6ab7fff6c6a8861110422114239c7d347e34eab37607ec9dae89b9` |
| `USBDRV/serial/nt-x86/rdcuser2.inf` | 3404 | `8ac59dc1d5cdffe07623d06d7dc476cd2f91dd8877a727e8e476629d5458d55e` |
| `USBDRV/serial/nt-x86/rdcuserc.inf` | 1602 | `6b7277074f8b5cf64ad6b148402f8cc83744a9ddb1a1583d738acaf18a15429b` |
| `USBDRV/serial/nt3-4/rdcuser.sys` | 127840 | `6d0f62ef0dee02c362d636cb7a7f0974eca840e0b239b39d62d25d3703641559` |
| `USBDRV/serial/nt3-4/rdcuserw.inf` | 10200 | `0897ac350396ecf2d69da32f79ad4f83914800b431c825adaeb619d64d772e25` |
| `USBDRV/storage/98-me/rdcumsc.sys` | 260224 | `19e0a3d629fb1a96ca6af310b6bbf737352cccb82923d037a513e3aed293fdf3` |
| `USBDRV/storage/98-me/rdcurtsm.inf` | 2692 | `2f1676055a247c5cc7ab545031dbc9378577bac34cae25a4f5d1dfb55f8160a7` |
| `USBDRV/test/uac1/98-me/README.TXT` | 1330 | `7a6ee9402a5f10010a28c92a88599a5fd7bb9ec3bf2fbb9151b38134553f006c` |
| `USBDRV/test/uac1/98-me/rdcuuac1.inf` | 4085 | `315ba8502235b3f652427b11f76ce81a6fc254256ba3ce3740d478744d2f3dd0` |
| `USBDRV/test/uac1/98-me/rdcuuac1.sys` | 68928 | `57c6b2f855ce4af976bcf11c34d747d5b4052cde9600eab7e3550a629bb9f439` |
| `USBDRV/video/98-me/rdcucam.exe` | 28672 | `d219a314059d7942003bd05bd742b754369490408fe28498f1cb36212d7050b8` |
| `USBDRV/video/98-me/rdcuvdu.inf` | 4464 | `84c6f7bfbcd056928e9c4ac2d23f11622c8f088fda47f88c612fa1f69cef9b19` |
| `USBDRV/video/98-me/rdcuvdu.sys` | 66016 | `39f156348d79a62682d32d65e1f035151f8374ab6d2b48fe05d04b40d4d5a4c9` |
| `USBDRV/video/nt-x86/rdcucam.exe` | 28672 | `d219a314059d7942003bd05bd742b754369490408fe28498f1cb36212d7050b8` |
| `USBDRV/video/nt-x86/rdcuvdu.inf` | 4464 | `84c6f7bfbcd056928e9c4ac2d23f11622c8f088fda47f88c612fa1f69cef9b19` |
| `USBDRV/video/nt-x86/rdcuvdu.sys` | 66016 | `39f156348d79a62682d32d65e1f035151f8374ab6d2b48fe05d04b40d4d5a4c9` |
| `nt-x64/cm/rdcucm.cat` | 2358 | `48a6a5a3ae84a813fd825e470fb0f62f1f82af25987c91b0928a898cc00fc375` |
| `nt-x64/cm/rdcucm.inf` | 13286 | `2fd3e3293475527be82b14cc3fc7bbb31bc0ee20e9bb42101806352078966816` |
| `nt-x64/cm/rdcucm.sys` | 727096 | `f87400386a8d0e421954f8c15c47d6633ff0f1201ceaf3b5490bc52078ef380e` |
| `nt-x64/cm/rdcucmf.cat` | 2360 | `d7d7dce3a0d32277ef244dd6c92918035b5f432c7f8e4461cc628c525f49508e` |
| `nt-x64/cm/rdcucmf.inx` | 10499 | `7ab7ca8d612ca66c4e758f75a6ac9e2b284c8959329309e7420cb2942c9ed03e` |
| `nt-x64/cm/tbnet/rdcunet.cat` | 2694 | `5a6f54e913023e042da87e7e63fcf49e33749fad23817a80b1e92af3324564a4` |
| `nt-x64/cm/tbnet/rdcunet.inf` | 3679 | `72db76e3ece87812e19ec28c4fa7a1bc234564f9093b7672cb85a52ad033eae7` |
| `nt-x64/cm/tbnet/rdcunet.sys` | 25144 | `d984bcd929706f373cae4196e095f969aeff060aa7c34b8de57311094e28d962` |
| `nt-x64/cm/tbnet/rdcunet6.sys` | 25144 | `ac250fa0443ddcdc3fea054328f596bef8f315ec5d9b1b42cdd5c323a84fd6e3` |
| `nt-x64/rdcuas.cat` | 2373 | `8d5ae3aa665517e2dcc7b1dca83d36439d420f648fcd2cdf690b2bdfdf8237ed` |
| `nt-x64/rdcuas.inf` | 5968 | `07b13fe261b77b285594d27bee76261c45a9fe3ee34463a30504677824e4b912` |
| `nt-x64/rdcuas.sys` | 144968 | `4258f5c6fa29bd5a4954aad9a86119d5c8c1f5dc86f952de5467ef67963da382` |
| `nt-x64/rdcuflpn.inf` | 1291 | `4498f0e6c29e5ce926a66338e7900e3f9d040f3f485a8a8ce997c14ed8ed49dc` |
| `nt-x64/rdcutest.cer` | 926 | `c7b3709529cb8defea354bed49969bb1df6928ad1e128662eb40e70c262b0fff` |
| `nt-x64/rdcuxhci.cat` | 2366 | `f14dd5405d928c52e126e1121323f29c37ec17a3c239ab86099c48e6ea16fb33` |
| `nt-x64/rdcuxhci.inf` | 12698 | `99869b44a31a4077344e041c9e442661377602e290518dbd32454946c91d996e` |
| `nt-x64/rdcuxhci.sys` | 727096 | `ce165441d5b8097fb61d637c35fb7bbabb62c86a80cefadcd189546a75f2eb5d` |
| `nt-x64/txtsetup.oem` | 2646 | `1b222a7e42a6a9a5c25e9b7b293b66701c14f06957a32de4c76333bac1bac8d0` |
| `nt-x86/cm/RDCUPFW.SYS` | 13564 | `422591aea09089ffbb94455bdd97f7eb11835ab7013062a2c61a394aa2de15ba` |
| `nt-x86/cm/rdcucm.inf` | 17593 | `f80c481839901b71207aef062748806b2c6097334bd68e1224ea2289eb2c202e` |
| `nt-x86/cm/rdcucm.sys` | 705499 | `413fd56b7c24058bcf4bc8d3f7715f6c74475377f543bd1c0a68ec5d80d5b1a2` |
| `nt-x86/cm/rdcucmf.inx` | 11569 | `0c66b28431921d072c54352c89fe43df66dde1b99869f8f6270493d18dd43932` |
| `nt-x86/cm/rdcuhlpr.sys` | 6912 | `ec4f08834f9093a0fb2b944a54e47ca466ea0f0c143be62480dfe7096058bd67` |
| `nt-x86/cm/tbnet/rdcunet.inf` | 5624 | `78887fe871a5c784bd7deb14216fda7b847b4784c1c962e8006fa3b7468dfbc8` |
| `nt-x86/cm/tbnet/rdcunet.sys` | 23212 | `a6cc120b6a2fc70354b9deae92acb34deaf1fa99e40bc8a18c0a604e17b4aec0` |
| `nt-x86/cm/tbnet/rdcunet6.sys` | 18432 | `a4fd58f19abaa1870e3d7f02c9d9d5901f7cb7a15b5795879e281060fb732f0d` |
| `nt-x86/rdcuas.inf` | 5968 | `07b13fe261b77b285594d27bee76261c45a9fe3ee34463a30504677824e4b912` |
| `nt-x86/rdcuas.sys` | 195296 | `d6b6fc71059ae9b139c06eedcc3896af8be1a3c4247144b2ba89abf0b5dfc670` |
| `nt-x86/rdcuehci.inf` | 7527 | `26769245dc5a74033be3efa6a140426e63de2a2bc0b1a7595ad97748f5b2696c` |
| `nt-x86/rdcuehci.sys` | 281101 | `39a537d4564cbccdf31ba490b7199763c4e25a509b32ef70c28692a728f7a210` |
| `nt-x86/rdcuflpn.inf` | 1291 | `4498f0e6c29e5ce926a66338e7900e3f9d040f3f485a8a8ce997c14ed8ed49dc` |
| `nt-x86/rdcuhlpr.sys` | 6912 | `ec4f08834f9093a0fb2b944a54e47ca466ea0f0c143be62480dfe7096058bd67` |
| `nt-x86/rdcuxhci.inf` | 49617 | `e25a10cf4a84546603976d51e337188424810aab756fd05321c272abf34f1b96` |
| `nt-x86/rdcuxhci.sys` | 644253 | `3351d463feea6affceac69f8b48da37004f04284ed7e0ac147ce29168444be9b` |
| `nt-x86/txtsetup.oem` | 7275 | `1a67558cb5bd44270f57dfbe8ab084340251e6e94d19346bc276000757eea410` |
| `nt3-4/cm/rdcucm.sys` | 705499 | `413fd56b7c24058bcf4bc8d3f7715f6c74475377f543bd1c0a68ec5d80d5b1a2` |
| `nt3-4/cm/rdcucmf.inx` | 11569 | `0c66b28431921d072c54352c89fe43df66dde1b99869f8f6270493d18dd43932` |
| `nt3-4/cm/rdcucmw.inf` | 9812 | `1645418de9e50613e9d059c85f371df823b8fb08acce4c3fa2ef81056424e104` |
| `nt3-4/cm/tbnet/nt31/oemsetup.inf` | 15025 | `3f16dc43e83e979167933b2c9a43cf4d65949fb220a44e993b6d27350bb479b9` |
| `nt3-4/cm/tbnet/nt31/rdcun31.sys` | 19580 | `a81be88e4424e0b43352809292ea482b1a21a46e07e9abfa8e614fc633c7d47f` |
| `nt3-4/cm/tbnet/oemsetup.inf` | 12957 | `1682c5a68c0a65c1de49901ea85af0586dc2eafc21264fd10c07b9c1ac8c4230` |
| `nt3-4/cm/tbnet/rdcunet.sys` | 17920 | `951142dd7b09252ab41e383f6989981b6936a47f795cbe88e50c5648541c8e23` |
| `nt3-4/rdcuehci.sys` | 281101 | `39a537d4564cbccdf31ba490b7199763c4e25a509b32ef70c28692a728f7a210` |
| `nt3-4/rdcuehcw.inf` | 7620 | `9e14d320e586540d3b596c538416d9c25ae573e325745820b3d3029f9370706c` |
| `nt3-4/rdcumsc.sys` | 260224 | `91ad9bba19ef0bad22d7ec96aabc058949885ec11101e932266fadce1d77db47` |
| `nt3-4/rdcumscw.inf` | 4744 | `4ee8a79ca7c8c555093bcfeb837699b7449bd07d45e7801df004539078ae3c63` |
| `nt3-4/rdcuusbd.sys` | 7168 | `6c0c751ca72f2a000e511bab6fe3f6e98545863787a27500b1e62848be52bd71` |
| `nt3-4/rdcuxhci.sys` | 644253 | `3351d463feea6affceac69f8b48da37004f04284ed7e0ac147ce29168444be9b` |
| `nt3-4/rdcuxhcw.inf` | 26924 | `e2053023bdfc17998214bc305481e323318470fbd9ebf6d1317dee7d4789eac1` |
| `readme.txt` | 29798 | `7ccb878d1bf921631683e4c4162632536d2bb6838f6f4e2fefb02899644df537` |
| `tools/rdcuinst/RDCUDI.EXE` | 19574 | `d929cd5fa1b303011766c29824e0e9a8457b2babd2707f8ad6916fd8db6342cc` |
| `tools/rdcuinst/RDCUFIN.EXE` | 708608 | `2a83f3d7e63251b7b049985b52f664b8ca42441ab9ce5ecd4f907d1eb82b2dc5` |
| `tools/rdcuinst/RDCUFN64.EXE` | 1081344 | `ebaa40a034270dab9ccb2cb75058000b4c0b4542bbbbb3f81d24a3586d9ee0b5` |
| `tools/rdcuinst/RDCUIN64.EXE` | 1831936 | `4da37a89480a8ba8593195b505be8a3faa3e8fac2ba0e3a11d9a88aacc1bf71b` |
| `tools/rdcuinst/RDCUINST.EXE` | 1166848 | `4d01d94fe78ff5d2475ff1b7e4b43181293b4031ad9d3b1ba58d79dec6b9ad46` |
| `tools/rdcuinst/RDCUSC64.EXE` | 1800192 | `5ba0374c7b7ecd4c7b1403c0164561f002cf1fa3ab5c765862f05ad928112509` |
| `tools/rdcuinst/RDCUSCR.EXE` | 1145344 | `9f3bbe612d318172f6c8ee6f564987e9d21bec64b98df0aaf660d0fc037de6d3` |
| `tools/rdcuinst/RDCUWIZ.EXE` | 1286144 | `4018adf9615dc2ac444d1a9b6e79d53145d3b0d049239d93e8bebc9d02b85eee` |
| `tools/rdcuinst/RDCUWZ31.EXE` | 1287168 | `8cdfab980f05bfc74a639ca9e11c702eede4de4142f2f050f58a7b75c12c4d9c` |
| `tools/rdcuinst/RDCUWZ64.EXE` | 1973248 | `2a1f69301e12cce1080e6a590a172b5f46a63ed1829da03034f80a08166704ab` |
| `tools/rdcuinst/README.TXT` | 50486 | `16d40f05c63642984553b70fbb204f0126a60012a26f99aff5ca38a1b89ff902` |
| `tools/rdcumark/RDCUMARK.EXE` | 188416 | `1cae0925362222bf7b16dc20bfaa2cd53aa90172e72214b333d4b8a4e1a3ed51` |
| `tools/rdcumark/RDCUMK64.EXE` | 219648 | `d5d30d8c1235932d0c6c5ceee1e34d24df998db4db7e909b7a349857cec38992` |
| `tools/rdcumark/README.TXT` | 4609 | `88af6632957108941890b8e4fb89ed287a105f9d45aae0fc85e85c63bcb7ddc9` |
| `tools/rdcuqual/QUALREP.BAT` | 3017 | `8494302d3c1076805ea84cdc2302e50826c3627eebdeb9c21753a8da2133bf32` |
| `tools/rdcuqual/RDCUQUAL.EXE` | 178494 | `121eb242f935a3a526d909d44e670736fe030f160f0c86ff79142223ec5da068` |
| `tools/rdcuqual/RDCUQUAL.TXT` | 41112 | `f49ac0a22994797068b9c54aedfcc251393f74ecc0416aa52b5b6da08ca150c7` |
| `tools/rdcutree/RDCUTR31.EXE` | 850944 | `d84206c2da1e644409a1a46c514904939ce95bbe1178d1d5324d3e2710229571` |
| `tools/rdcutree/RDCUTR32.EXE` | 860160 | `9f6a90c9d799c56b8d85206090ff58930848e6397ace115ec10216ff43e2c418` |
| `tools/rdcutree/RDCUTR64.EXE` | 1166336 | `26084cbaf6646cede5263633092fbf9d231ab2ff00097f307b7be9bbe240f5e9` |
| `tools/rdcutree/README.TXT` | 39517 | `88dd3e1bf06cec37dd2999de1a2e7a93a1ea03f735378a7cde4d9713bd1d6769` |

## Release 0.2.2.0

[releases/0.2.2.0/](0.2.2.0/) holds the exact files from the base download.

- Release source (rdc-usb-windows) is commit `aeb6a7a7ce624f3d202e82ac23244b1eadb6e4df`.
- Release scope is `noboot`.
- rdc-usb-core (xHCI) is pinned at `949435b329e279a9f34297e9834f2c30a1549b9e`.
- rdc-usb-core (EHCI) is pinned at `949435b329e279a9f34297e9834f2c30a1549b9e`.
- rdc-usb-function-drivers is pinned at `82662ce2335a8982175ae24c0b29291f01bfbef2`.

GATES ACCEPTED WITH EXCEPTIONS.

The guest gates ran on the signed download (SHA-256 `8d85911bd5400543992994f5f28c2b459d4be1810d68de456f05515e62221610`). The Windows 98 SE leg `98se-xhci` did not pass in its first round: the system stopped just after the first USB stick was plugged in, and the cause is not known. Later runs of the leg did not repeat it, and some of them did not complete (the launch of a test program gave no output before the time limit, or a shutdown did not finish). The maintainer released with this as a known limit. Several other legs passed only on a rerun (emulator readings).

Install legs and later readings of the download, with every exception and rerun: [docs/testing/release-install-0.2.2.0.md](../docs/testing/release-install-0.2.2.0.md).

Windows x64 signing certificate thumbprint `72631CD4C2BBFE8D2B9DC2128ED4F7147C363C55`.

| Download | Bytes | SHA-256 |
|---|---:|---|
| `rdc-usb-windows-0.2.2.0.zip` | 14838631 | `8d85911bd5400543992994f5f28c2b459d4be1810d68de456f05515e62221610` |
| `rdc-usb-f6-2kxp-x86-0.2.2.0.img` | 1474560 | `87eb48c6314113afa2afe3448fdddc98546f39fb3750bfc6481fe2644ee2d222` |
| `rdc-usb-f6-xp-x64-0.2.2.0.img` | 1474560 | `f1f1571777f91bd9a7fd4d10e4fa39581e4a7e987d19fff815e9fbab479a13c5` |

Compared with snapshot 0.2.1.0: 18 unchanged, 0 added, 0 removed, 174 changed.

| Path | Bytes | SHA-256 |
|---|---:|---|
| `95/RDCUPFW.VXD` | 13469 | `86e3cd69f7567b56720c164ff9b3fe458371ca356f969baa1c222c9f63dcc2ab` |
| `95/cm/rdcucm.sys` | 705499 | `f77f75305a64eda300732b00d2b1b9b88454c1108c4842131e4774a5f20a52ec` |
| `95/cm/rdcucmw.inf` | 9812 | `ff2c7e2273ee07d6b1ee8ffb7103a29c345879f9fe24b1c3367f05525bdbf7d7` |
| `95/cm/tbnet/rdcun95.inf` | 1107 | `6b343e6c89d7276c0e49e50c9386bfcce5860e34da40fe1a37e7f4c17eea4a34` |
| `95/cm/tbnet/rdcun95.sys` | 16896 | `755bef6cdea8c26803696eceaedb30711ec9d521a022b0e195530d7e13894f73` |
| `95/rdcuehci.sys` | 281005 | `2e5623a0d893c228b7e62d030a2153040800657d9f5739090740fad0f8cbef87` |
| `95/rdcuehcw.inf` | 7620 | `b84ee6e5eea7a46fe52b313f45d1288fb9883305fa7266b98f0cf6a06f0456ae` |
| `95/rdcumsc.sys` | 260224 | `20b78aa60407762fcf14c2d9b06227e6c103535f9f18d84ca9467cf26a9eb9ac` |
| `95/rdcumscw.inf` | 4744 | `34585923b4d051c1b05cb996f061f0e5374ce3c98bab1332607aa1f9c1afb364` |
| `95/rdcumsio.pdr` | 15251 | `0945a3ce1a2a793e61867aa448e146f0173451f6b23ddd65abb01d95114c0189` |
| `95/rdcumsiw.inf` | 1114 | `321aeeeb4bf4dc32c5cbfc53e347b6ba4598360e1e573e4a514310b366be37db` |
| `95/rdcupg.dll` | 8544 | `f87bc68fa3e044ce7a84229ee189c327a8ff30c81e0770b26274ff82e3689f3f` |
| `95/rdcuusbd.sys` | 7168 | `56f8e0702d6701ee1db8dbadaad5785e88c8d33e63cd63b4c40327f85e40f4d1` |
| `95/rdcuxhci.sys` | 645373 | `dccea5aaaaf5de7d22d5690d1e56e566161cfe49544e6acb7c0b6aef3fe70712` |
| `95/rdcuxhcw.inf` | 26924 | `e60c6c784c6b033432589446d5102878b9ab23d1ca5c4b2b64ad5e0c642b0b9b` |
| `98-me/RDCUMSBT.TXT` | 392 | `8f307dcfab22ba6fa0eabd2bfeee932638fae949f7ccf6e4fcfe264807ff64dc` |
| `98-me/cm/RDCUPFW.VXD` | 13469 | `86e3cd69f7567b56720c164ff9b3fe458371ca356f969baa1c222c9f63dcc2ab` |
| `98-me/cm/rdcucm.inf` | 17593 | `8e630ec837089a48cbdc1837e7f7710d608839349ed03bbdfb011907011d2606` |
| `98-me/cm/rdcucm.sys` | 705499 | `f77f75305a64eda300732b00d2b1b9b88454c1108c4842131e4774a5f20a52ec` |
| `98-me/cm/tbnet/rdcunet.inf` | 5624 | `9908a17f1b3e620171c939e5bee0a8d64568dd02cf4391676443549df44497c6` |
| `98-me/cm/tbnet/rdcunet.sys` | 23212 | `a0d0155c24e3f4df5cd8242226c05219b8a37efffc760013a5ac799b07798d35` |
| `98-me/fe/rdcuxhci.inf` | 49132 | `a55f336fc7b129ad91a467e5f1b1e44226d84d0952a2fe6595fe4876bbb3fb12` |
| `98-me/rdcuas.inf` | 5968 | `e48fd06a8febc16b8c5dc1cbddea97922939e1351115c802866dd54de375ea3b` |
| `98-me/rdcuas.sys` | 195296 | `ed49aac1572408340988630d4fe96e07d3d4b61b1043d477fd8e858c4e5c34cc` |
| `98-me/rdcuasio.inf` | 2089 | `ef4f00256f0cd3819f67e196b394dd22ace55dbcebaa731e9df88f20abe5effe` |
| `98-me/rdcuasio.pdr` | 7849 | `aa96e391100a23f2b8dfb26acf3b5c1193fe67dae3b6e938d3a194237f31e302` |
| `98-me/rdcuehci.inf` | 7527 | `48f5e535c8cd046ef07ef9a12cba2e6f7b2d5aadd0aec53b641310bf31ddb199` |
| `98-me/rdcuehci.sys` | 281005 | `2e5623a0d893c228b7e62d030a2153040800657d9f5739090740fad0f8cbef87` |
| `98-me/rdcumsc.inf` | 3899 | `f40c9629b76f983e7f171113b887cc68a5355b3a156d990b0d28741f96480697` |
| `98-me/rdcumsc.sys` | 260224 | `a4dd92a4b10f011149ec31c16c44590d0bc03629cbb278b9af6773cebc7377da` |
| `98-me/rdcumsio.inf` | 2004 | `aab2c270347aeaef859dd13f98f8ef3bb357a260f54ac74caa5c0e79eb4790b4` |
| `98-me/rdcumsio.pdr` | 15251 | `0945a3ce1a2a793e61867aa448e146f0173451f6b23ddd65abb01d95114c0189` |
| `98-me/rdcuxhci.inf` | 49617 | `106cb7c1fef01dbdc4668ef5b8d7ec6a5c8d4bcbe8fd0c5fc5c0fc5a20636de1` |
| `98-me/rdcuxhci.sys` | 645373 | `dccea5aaaaf5de7d22d5690d1e56e566161cfe49544e6acb7c0b6aef3fe70712` |
| `INSTALL.BAT` | 5077 | `19c99f898903497b43707fc8ef01c0107eaf6d86f8143acb486a83fe45525e61` |
| `INTEGRATE.TXT` | 11675 | `c7a9564ad4f59bae08cd54356431b418a27c413400e017ab53cb6001dd0fcfe3` |
| `LICENSE` | 18431 | `189b1af95d661151e054cea10c91b3d754e4de4d3fecfb074c1fb29476f7167b` |
| `LICENSE-docs.md` | 2752 | `0d80b1bc69363ea26a544b8f0b0d46539b90ffbd50894b098358381ee59968a1` |
| `SETTINGS.TXT` | 38639 | `7002122427aa402ef95da103a1a44357d65641067a1a8654d82f084187895406` |
| `SETUP.EXE` | 78336 | `67b45275f3e78c99313d416e611b6265810f7d315e92626f3d4c3e0979043776` |
| `SHA256.TXT` | 17827 | `3bf72cf10141482c064d163a65eff2d7d2ca93700d306ad942eaef6199c72731` |
| `USBDRV/audio/95/rdcuau95.inf` | 1085 | `ee2882bfc4d2a6ef2895fd3ed11c9ad70aab317f45cd3cb7cda730dd1a753ec6` |
| `USBDRV/audio/95/rdcuaud.sys` | 134848 | `5ab918818e2b1424523347a9d90f9702dd30d93a9a37bd391dfd16879dd5fd54` |
| `USBDRV/audio/98-me/rdcuaud.inf` | 11763 | `35655aee18b12383ce805a4569b7ce26ea13a8346080fb4f5e24e606da08d403` |
| `USBDRV/audio/98-me/rdcuaud.sys` | 134848 | `1a6982b57f76d9714f270655eb921b08caceb335db087ce43e53f346d928690b` |
| `USBDRV/audio/nt-x64/rdcuaud.cat` | 2377 | `f0160bb68c0e7a4f888bbbbc6c437d6bc808326fec4595ad4df86eb4bdc34dd3` |
| `USBDRV/audio/nt-x64/rdcuaud.inf` | 11763 | `35655aee18b12383ce805a4569b7ce26ea13a8346080fb4f5e24e606da08d403` |
| `USBDRV/audio/nt-x64/rdcuaud.sys` | 173128 | `48ca144c6cfdbdd688e015d05a347ef87dfed92980f8694006d2d2095193d745` |
| `USBDRV/audio/nt-x86/rdcuaud.inf` | 11763 | `35655aee18b12383ce805a4569b7ce26ea13a8346080fb4f5e24e606da08d403` |
| `USBDRV/audio/nt-x86/rdcuaud.sys` | 134848 | `1a6982b57f76d9714f270655eb921b08caceb335db087ce43e53f346d928690b` |
| `USBDRV/audio/nt3-4/rdcuaud.sys` | 134848 | `5ab918818e2b1424523347a9d90f9702dd30d93a9a37bd391dfd16879dd5fd54` |
| `USBDRV/audio/nt3-4/rdcuauwn.inf` | 1074 | `c8a2b06ef819118ecb705e8146788bcfadae7ec0b22df62e60f138a961f1f9e8` |
| `USBDRV/cdc/nt-x64/rdcucdc.inf` | 9625 | `61fba30642a9405b4e86589edd7eacae38d74665fb70b3b892b5f2319c38937e` |
| `USBDRV/cdc/nt-x86/rdcucdc.inf` | 9625 | `61fba30642a9405b4e86589edd7eacae38d74665fb70b3b892b5f2319c38937e` |
| `USBDRV/cdc/nt-x86/rdcucdcm.inf` | 8450 | `aa3c5c44b0e4df4d43ad1b0552085c74d9e9ccbf6dd51c7e449dfcc7a5bb1b2a` |
| `USBDRV/floppy/98-me/rdcuflp9.inf` | 1332 | `b70f1039502e8480a9a0706cb46665787ff02c5ea496df14bd8b1f77d6fc46e3` |
| `USBDRV/floppy/98-me/rdcuflpm.inf` | 1240 | `1733916c04c37cc8a62f3cee03faf15ef187de6406b77e5a6b705607cfac3e5f` |
| `USBDRV/gamepad/98-me/rdcupad.sys` | 27136 | `3fa92f4dd39e6789a4aadd5819c2db9ca2081c431366b017450cfe387fdcc938` |
| `USBDRV/gamepad/98-me/rdcupad9.inf` | 11079 | `f4c3224bf3d31650fa5a69766f4d72dae9d00d640d4593ea00b90696458ad532` |
| `USBDRV/gamepad/nt-x64/rdcupad.cat` | 2379 | `3ecdd5aa84840a2e4dcc237abcd9831d45668719246a452d250434cac88a56a2` |
| `USBDRV/gamepad/nt-x64/rdcupad.sys` | 36936 | `9272325c4f8ce5993e64896987a43cb57bae79605492384971f418127926c91e` |
| `USBDRV/gamepad/nt-x64/rdcupadx.inf` | 7889 | `187c5550c4b3cccf24c5f09afa89d47ba429df49ec6aa70a2cf30d96f5c3aa1a` |
| `USBDRV/gamepad/nt-x86/rdcupad.sys` | 27136 | `3fa92f4dd39e6789a4aadd5819c2db9ca2081c431366b017450cfe387fdcc938` |
| `USBDRV/gamepad/nt-x86/rdcupad2.inf` | 11063 | `c92439fbd77e5eb1931adc1ed877d0d5c9d02c6fe163ee12463d5ed71ecd219f` |
| `USBDRV/gamepad/nt-x86/rdcupadx.inf` | 7889 | `187c5550c4b3cccf24c5f09afa89d47ba429df49ec6aa70a2cf30d96f5c3aa1a` |
| `USBDRV/hid/95/hidclass.sys` | 59552 | `2d3f3d27c090bde0c3b64880a6308f5cdafcc12596e4db7457c200410ec482aa` |
| `USBDRV/hid/95/rdcuhdu.inf` | 3624 | `5d1e0e982ad891818198e79cf453b32f9573b579d944eae44466f746c142da04` |
| `USBDRV/hid/95/rdcuhdu.sys` | 57344 | `40dc70fab61e97c6257df67cfc67ddfe97145f4e89264454ac3fb047bcde67e3` |
| `USBDRV/hid/nt3-4/hidclass.sys` | 59552 | `2d3f3d27c090bde0c3b64880a6308f5cdafcc12596e4db7457c200410ec482aa` |
| `USBDRV/hid/nt3-4/rdcuhdu.inf` | 3624 | `5d1e0e982ad891818198e79cf453b32f9573b579d944eae44466f746c142da04` |
| `USBDRV/hid/nt3-4/rdcuhdu.sys` | 57344 | `40dc70fab61e97c6257df67cfc67ddfe97145f4e89264454ac3fb047bcde67e3` |
| `USBDRV/midi/95/rdcumd95.inf` | 642 | `6a766e3ac52b503372f0581f142a59de30a04715c890ebdcb3e260a9f3e380a9` |
| `USBDRV/midi/95/rdcumidi.sys` | 58944 | `4c4aa2f8792367f787221feb8c334393742f363817064509cda4d40016d1c59c` |
| `USBDRV/midi/98-me/rdcumidi.inf` | 5356 | `0e810051b3a3c746dd92b88dcb9b20aa81563fa461d1fd1c67ae39d039ee75a1` |
| `USBDRV/midi/98-me/rdcumidi.sys` | 58944 | `681180c93ce3180b515b85a83529511f20978940b2df1c275d3582b24bbb2ffd` |
| `USBDRV/midi/nt-x64/rdcumidi.cat` | 2381 | `21ffd8b162eaeaf7c46a52c86fc5be7333e411f954d1792efb6d1d4e0de21941` |
| `USBDRV/midi/nt-x64/rdcumidi.inf` | 5356 | `0e810051b3a3c746dd92b88dcb9b20aa81563fa461d1fd1c67ae39d039ee75a1` |
| `USBDRV/midi/nt-x64/rdcumidi.sys` | 71752 | `e2d0df09401118a7099b42c6074c3ebf79b8afd9470cd3018ccba8733408be9b` |
| `USBDRV/midi/nt-x86/rdcumidi.inf` | 5356 | `0e810051b3a3c746dd92b88dcb9b20aa81563fa461d1fd1c67ae39d039ee75a1` |
| `USBDRV/midi/nt-x86/rdcumidi.sys` | 58944 | `681180c93ce3180b515b85a83529511f20978940b2df1c275d3582b24bbb2ffd` |
| `USBDRV/midi/nt3-4/rdcumdwn.inf` | 686 | `af187046907a00aac80af487965f027ff28337a5f4d93c3dc4e46f27a9c2afb8` |
| `USBDRV/midi/nt3-4/rdcumidi.sys` | 58944 | `4c4aa2f8792367f787221feb8c334393742f363817064509cda4d40016d1c59c` |
| `USBDRV/network/nt-x64/rdcurnds.inf` | 2873 | `f3adc2ad80df76bdd18c6212b645e981241f21f3399a6485d7ad5e0c6fc35d5b` |
| `USBDRV/network/nt-x86/rdcurnds.inf` | 2873 | `f3adc2ad80df76bdd18c6212b645e981241f21f3399a6485d7ad5e0c6fc35d5b` |
| `USBDRV/printer/95/rdcuprmn.dll` | 28672 | `a065d613e880943c765765ebf0c8c0afb7dfdacce8a880905199d29a56625691` |
| `USBDRV/printer/95/rdcuprn.sys` | 48000 | `90d737d312ad1e49ab419ec02d71177f63649ce84af70f792f400813d62ef42b` |
| `USBDRV/printer/95/rdcuprnw.inf` | 1348 | `f245e1cb7d0dffaec633c7af486edcc5e336c946897f4f7fd9ff40d2178db1c4` |
| `USBDRV/printer/98-me/rdcuprmn.dll` | 28672 | `56a86186d86d68f678bbc8e4c4483d23deba6b422cc533d9bada8d3edcfb2a76` |
| `USBDRV/printer/98-me/rdcuprn.inf` | 2655 | `33711840a4dd15a9df7426c417af136837e9fad526ec4d4cd5c38b302102b062` |
| `USBDRV/printer/98-me/rdcuprn.sys` | 48000 | `a128eecc34a59d25d4fb0b054c71930ef8a86074b70cd4fcf3483f8fa594abe7` |
| `USBDRV/printer/98-me/rdcuprnm.inf` | 1114 | `9b7eaf061989222e0abc813553b332fdbf016939b93f1505253d080bc2008d74` |
| `USBDRV/printer/nt3-4/rdcuprmn.dll` | 28672 | `a065d613e880943c765765ebf0c8c0afb7dfdacce8a880905199d29a56625691` |
| `USBDRV/printer/nt3-4/rdcuprn.sys` | 48000 | `90d737d312ad1e49ab419ec02d71177f63649ce84af70f792f400813d62ef42b` |
| `USBDRV/printer/nt3-4/rdcuprnw.inf` | 1348 | `f245e1cb7d0dffaec633c7af486edcc5e336c946897f4f7fd9ff40d2178db1c4` |
| `USBDRV/ptp/98-me/rdcuptpm.inf` | 1965 | `a53fa946c8cbd9f259c3c69c3b4414f04f1b6d512ba181c4d4a8f75a78e9f6b0` |
| `USBDRV/rdc-usb-function-drivers.cer` | 936 | `f1184b06ba9b03804bcb20a1df0a4519831e3a20f03524665face9be7fdd1904` |
| `USBDRV/serial/95/rdcuser.sys` | 127840 | `01d0820eb384f94beb91ebc4e2a5567ecd489f9649183f4f6388011d6c85a87b` |
| `USBDRV/serial/95/rdcuserw.inf` | 10152 | `b06d5e0fbbd20c3913c86727fd9d77cd7c2e1b4f871c5b2261070cad4515c654` |
| `USBDRV/serial/95/rdcusrpd.vxd` | 6821 | `775385b74e63aa0c4a3d8d0423c1f0414d903af43d83afa646cccc8267e4ae74` |
| `USBDRV/serial/98-me/rdcuser.sys` | 127840 | `ed9fbf77865ab6fa179a89d175caae03915d56184954bbcbab0ef1e1a7d0f5d4` |
| `USBDRV/serial/98-me/rdcuser9.inf` | 15072 | `08f938966cbfa796faa1384ad680f917cbd53840bb5742b07d741ff4cd938369` |
| `USBDRV/serial/98-me/rdcusrpd.vxd` | 6821 | `775385b74e63aa0c4a3d8d0423c1f0414d903af43d83afa646cccc8267e4ae74` |
| `USBDRV/serial/nt-x64/rdcuser.cat` | 2703 | `3b3e686ac27127a93d41c88c2d7675520d33aa621131f08555df30568af196c8` |
| `USBDRV/serial/nt-x64/rdcuser.sys` | 142920 | `5b49030ffc5c98e52da0a1bba80635d7a583f81aeba552d7c5b9bfecf072d32b` |
| `USBDRV/serial/nt-x64/rdcuser2.inf` | 3404 | `e678a4746de5aee76f4649218f6ef50c7e860b624f42267677609ff52a3f7eee` |
| `USBDRV/serial/nt-x64/rdcuserc.inf` | 1602 | `0565f55c5e8207729391350d031bdfcab1740bdee670b9ca32b9b1752f06d07a` |
| `USBDRV/serial/nt-x86/rdcuser.sys` | 127840 | `ed9fbf77865ab6fa179a89d175caae03915d56184954bbcbab0ef1e1a7d0f5d4` |
| `USBDRV/serial/nt-x86/rdcuser2.inf` | 3404 | `e678a4746de5aee76f4649218f6ef50c7e860b624f42267677609ff52a3f7eee` |
| `USBDRV/serial/nt-x86/rdcuserc.inf` | 1602 | `0565f55c5e8207729391350d031bdfcab1740bdee670b9ca32b9b1752f06d07a` |
| `USBDRV/serial/nt3-4/rdcuser.sys` | 127840 | `01d0820eb384f94beb91ebc4e2a5567ecd489f9649183f4f6388011d6c85a87b` |
| `USBDRV/serial/nt3-4/rdcuserw.inf` | 10200 | `5b1726eca5b08f2aafd92d4d7d5aff40813b0a40a943550bedbf78244d9faa33` |
| `USBDRV/storage/98-me/rdcumsc.sys` | 260224 | `a4dd92a4b10f011149ec31c16c44590d0bc03629cbb278b9af6773cebc7377da` |
| `USBDRV/storage/98-me/rdcurtsm.inf` | 2692 | `e261525cb2af9e6f8236c2236171e202a6c3a9f431d0afb480c63a127c847335` |
| `USBDRV/test/uac1/98-me/README.TXT` | 1330 | `7a6ee9402a5f10010a28c92a88599a5fd7bb9ec3bf2fbb9151b38134553f006c` |
| `USBDRV/test/uac1/98-me/rdcuuac1.inf` | 4085 | `acab3e7a7bc36a8ac20949b5e0628ed30a97e5ba871eea55da2ff246da453796` |
| `USBDRV/test/uac1/98-me/rdcuuac1.sys` | 68928 | `2818a7d042b60bfd4c1e98b7fc1e1b66c0a262a9bdd68a165c4c1c114d11061c` |
| `USBDRV/video/98-me/rdcucam.exe` | 28672 | `3d1f8fb1fab0cc33a6ec30fd6ce9706a1f6983c7b6fb28d1c9feff4b5ed6e33c` |
| `USBDRV/video/98-me/rdcuvdu.inf` | 4464 | `973d13e053b7bbee1add3053014fce0b1a611c022f4e6edee4a1153842c780fc` |
| `USBDRV/video/98-me/rdcuvdu.sys` | 66016 | `baaaf9355bba513b38389281ef3a8019f4695a5b89cf6e8ae44d7b1e46dc3b25` |
| `USBDRV/video/nt-x86/rdcucam.exe` | 28672 | `3d1f8fb1fab0cc33a6ec30fd6ce9706a1f6983c7b6fb28d1c9feff4b5ed6e33c` |
| `USBDRV/video/nt-x86/rdcuvdu.inf` | 4464 | `973d13e053b7bbee1add3053014fce0b1a611c022f4e6edee4a1153842c780fc` |
| `USBDRV/video/nt-x86/rdcuvdu.sys` | 66016 | `baaaf9355bba513b38389281ef3a8019f4695a5b89cf6e8ae44d7b1e46dc3b25` |
| `nt-x64/cm/rdcucm.cat` | 2358 | `59154718387604db61f86885ecf053e4fe2034c91c339d78c259b131e4554413` |
| `nt-x64/cm/rdcucm.inf` | 13286 | `56294a5cb4a600d5ff6cc138bdaa7a39f5dc8daa4d4886d5f299eba682cb60b3` |
| `nt-x64/cm/rdcucm.sys` | 727096 | `135443554e43d057b02baf91c3a84ada21ac3c4364601382d2e9b699179f34ce` |
| `nt-x64/cm/rdcucmf.cat` | 2360 | `16a0483e3a64b3050b7ad69f9b87bf0f11963ad3e6030ed4cd28f467d004cf17` |
| `nt-x64/cm/rdcucmf.inx` | 10499 | `571f38b54f2f6224027770be6549f737e4280ba79abeaa3a27ac626794dac5d1` |
| `nt-x64/cm/tbnet/rdcunet.cat` | 2694 | `f88e40d3b0a36d71bc6d2313100c8493a0de3963e4de8d0edead9c4b2e557f08` |
| `nt-x64/cm/tbnet/rdcunet.inf` | 3679 | `64c96e567d0009d6bdde755d6e805be7d39f99d353f7f2d694b89a63e9067869` |
| `nt-x64/cm/tbnet/rdcunet.sys` | 25144 | `b9cc546b21984c4bedcece388b977ce304034948a633a2a59a8ba0096ae2916f` |
| `nt-x64/cm/tbnet/rdcunet6.sys` | 25144 | `22818f6f6d6130dcf954ee8c00cef342271a4d1dc3bb401cc5996ed8c484ce40` |
| `nt-x64/rdcuas.cat` | 2373 | `8149767261c789878c910220f5806d0f068d5b9022ca5171ad9ec121a69de041` |
| `nt-x64/rdcuas.inf` | 5968 | `e48fd06a8febc16b8c5dc1cbddea97922939e1351115c802866dd54de375ea3b` |
| `nt-x64/rdcuas.sys` | 144968 | `88a07af2f3984fbe0076aaf8a87000ede18609ca6b28dedcda55c860e6ef0218` |
| `nt-x64/rdcuflpn.inf` | 1291 | `2396feeb05eb58fb0cfb010492dd3d44b356d3576d3ac4d77037baf5d4c017de` |
| `nt-x64/rdcutest.cer` | 926 | `c7b3709529cb8defea354bed49969bb1df6928ad1e128662eb40e70c262b0fff` |
| `nt-x64/rdcuxhci.cat` | 2366 | `18e7b80d5820d5e12ed0f3bbee8bfeac7facd9c5795c74b4fa81c0ece9460ca3` |
| `nt-x64/rdcuxhci.inf` | 12698 | `8ca91a261f241715edc4384455983dfa8b8bf7c364e7ad4829e37a21e3ea5d42` |
| `nt-x64/rdcuxhci.sys` | 729144 | `bfee46e725c837c05cdd845c3197e62c43d117e608e8fba11dce2eff2343009e` |
| `nt-x64/txtsetup.oem` | 2646 | `1b222a7e42a6a9a5c25e9b7b293b66701c14f06957a32de4c76333bac1bac8d0` |
| `nt-x86/cm/RDCUPFW.SYS` | 13564 | `5aeac8265bf7c0ab570551f44d4b707fde547da68a1cdb7dfb369a2c9fa33abe` |
| `nt-x86/cm/rdcucm.inf` | 17593 | `8e630ec837089a48cbdc1837e7f7710d608839349ed03bbdfb011907011d2606` |
| `nt-x86/cm/rdcucm.sys` | 705499 | `f77f75305a64eda300732b00d2b1b9b88454c1108c4842131e4774a5f20a52ec` |
| `nt-x86/cm/rdcucmf.inx` | 11569 | `2f74998610818645054fd6222cc4e7841262c56e7bbcc70ee7a89a13bdccbf33` |
| `nt-x86/cm/rdcuhlpr.sys` | 6912 | `7c4c7c7232276761b958a87cae4153b62545a58f86abb6426d544d01579a73fd` |
| `nt-x86/cm/tbnet/rdcunet.inf` | 5624 | `9908a17f1b3e620171c939e5bee0a8d64568dd02cf4391676443549df44497c6` |
| `nt-x86/cm/tbnet/rdcunet.sys` | 23212 | `a0d0155c24e3f4df5cd8242226c05219b8a37efffc760013a5ac799b07798d35` |
| `nt-x86/cm/tbnet/rdcunet6.sys` | 18432 | `440e49b2b23472b4b7d9ee25e4d3770a09e248517b3cebd7e813b7cab214a8f7` |
| `nt-x86/rdcuas.inf` | 5968 | `e48fd06a8febc16b8c5dc1cbddea97922939e1351115c802866dd54de375ea3b` |
| `nt-x86/rdcuas.sys` | 195296 | `ed49aac1572408340988630d4fe96e07d3d4b61b1043d477fd8e858c4e5c34cc` |
| `nt-x86/rdcuehci.inf` | 7527 | `48f5e535c8cd046ef07ef9a12cba2e6f7b2d5aadd0aec53b641310bf31ddb199` |
| `nt-x86/rdcuehci.sys` | 281005 | `2e5623a0d893c228b7e62d030a2153040800657d9f5739090740fad0f8cbef87` |
| `nt-x86/rdcuflpn.inf` | 1291 | `2396feeb05eb58fb0cfb010492dd3d44b356d3576d3ac4d77037baf5d4c017de` |
| `nt-x86/rdcuhlpr.sys` | 6912 | `7c4c7c7232276761b958a87cae4153b62545a58f86abb6426d544d01579a73fd` |
| `nt-x86/rdcuxhci.inf` | 49617 | `106cb7c1fef01dbdc4668ef5b8d7ec6a5c8d4bcbe8fd0c5fc5c0fc5a20636de1` |
| `nt-x86/rdcuxhci.sys` | 645373 | `dccea5aaaaf5de7d22d5690d1e56e566161cfe49544e6acb7c0b6aef3fe70712` |
| `nt-x86/txtsetup.oem` | 7275 | `1a67558cb5bd44270f57dfbe8ab084340251e6e94d19346bc276000757eea410` |
| `nt3-4/cm/rdcucm.sys` | 705499 | `f77f75305a64eda300732b00d2b1b9b88454c1108c4842131e4774a5f20a52ec` |
| `nt3-4/cm/rdcucmf.inx` | 11569 | `2f74998610818645054fd6222cc4e7841262c56e7bbcc70ee7a89a13bdccbf33` |
| `nt3-4/cm/rdcucmw.inf` | 9812 | `ff2c7e2273ee07d6b1ee8ffb7103a29c345879f9fe24b1c3367f05525bdbf7d7` |
| `nt3-4/cm/tbnet/nt31/oemsetup.inf` | 15025 | `3f16dc43e83e979167933b2c9a43cf4d65949fb220a44e993b6d27350bb479b9` |
| `nt3-4/cm/tbnet/nt31/rdcun31.sys` | 19580 | `be0b476e1ac2a98b2406780a4b33ed24c88e1a052bb26c70b9198e483c8c28ba` |
| `nt3-4/cm/tbnet/oemsetup.inf` | 12957 | `1682c5a68c0a65c1de49901ea85af0586dc2eafc21264fd10c07b9c1ac8c4230` |
| `nt3-4/cm/tbnet/rdcunet.sys` | 17920 | `a6ecd050d80ef50155edde9491100db8ed55c311d8f6adba37e251c20c62ff9a` |
| `nt3-4/rdcuehci.sys` | 281005 | `2e5623a0d893c228b7e62d030a2153040800657d9f5739090740fad0f8cbef87` |
| `nt3-4/rdcuehcw.inf` | 7620 | `b84ee6e5eea7a46fe52b313f45d1288fb9883305fa7266b98f0cf6a06f0456ae` |
| `nt3-4/rdcumsc.sys` | 260224 | `20b78aa60407762fcf14c2d9b06227e6c103535f9f18d84ca9467cf26a9eb9ac` |
| `nt3-4/rdcumscw.inf` | 4744 | `34585923b4d051c1b05cb996f061f0e5374ce3c98bab1332607aa1f9c1afb364` |
| `nt3-4/rdcuusbd.sys` | 7168 | `56f8e0702d6701ee1db8dbadaad5785e88c8d33e63cd63b4c40327f85e40f4d1` |
| `nt3-4/rdcuxhci.sys` | 645373 | `dccea5aaaaf5de7d22d5690d1e56e566161cfe49544e6acb7c0b6aef3fe70712` |
| `nt3-4/rdcuxhcw.inf` | 26924 | `e60c6c784c6b033432589446d5102878b9ab23d1ca5c4b2b64ad5e0c642b0b9b` |
| `readme.txt` | 30110 | `7a5858d95f61bbca2700c2498c6465c65677c1ba9f2c49d23ea9108f1e475707` |
| `tools/rdcuinst/RDCUDI.EXE` | 19574 | `2d6aabb2ffc36d7b7e030e75a365b0ca1b7fa2e114515892581884ac9a27972b` |
| `tools/rdcuinst/RDCUFIN.EXE` | 724992 | `2e972c4758eeacc5a3b309ccdc13aab843e335b5116b27f088c3ac8e0ac54720` |
| `tools/rdcuinst/RDCUFN64.EXE` | 1106432 | `2d0a3e1d389687eef039ac5a375ca72172676d19ec8029aa3b8c2683a293cda1` |
| `tools/rdcuinst/RDCUIN64.EXE` | 1849344 | `abaa0e8e855c6ca61ba0b8d7a6addca7518030ec202105ae350c9a1d53bdd50b` |
| `tools/rdcuinst/RDCUINST.EXE` | 1179648 | `3b644cbe7adfa912ffdfdeb29dbf5a3c586a5b5e556061093dfbd0b7fb333e6b` |
| `tools/rdcuinst/RDCUSC64.EXE` | 1818112 | `b1eecad241e290e42229b79cdbbc01627ba00d2139e5820c605009c510994746` |
| `tools/rdcuinst/RDCUSCR.EXE` | 1158656 | `e654bd2719e231b65f7d5eda7e8d0265673ef4731161409abd4832d746941f85` |
| `tools/rdcuinst/RDCUWIZ.EXE` | 1302528 | `e1678b009ffdff6071e1ef2d3ff094334276913060fe3d7616fba1d8ace79a1d` |
| `tools/rdcuinst/RDCUWZ31.EXE` | 1300992 | `e27fc2228f0c8fdc2e10d7c13bc42987c7c16692262feb5f0cd87f84207893cb` |
| `tools/rdcuinst/RDCUWZ64.EXE` | 1991168 | `a8af5e29cef3966e71185f37e7c66ff33cee2a6269bf60244d72c974fe87a258` |
| `tools/rdcuinst/README.TXT` | 50486 | `16d40f05c63642984553b70fbb204f0126a60012a26f99aff5ca38a1b89ff902` |
| `tools/rdcumark/RDCUMARK.EXE` | 188416 | `e80dd70caad1b7b34763a040c26c5f9dd918f060493f9615dd4dc160f43c284d` |
| `tools/rdcumark/RDCUMK64.EXE` | 219648 | `6eff4a1e9117afa84d9e703170a69befb5ab53db992b5e35da8d48e43d81d9ac` |
| `tools/rdcumark/README.TXT` | 4609 | `88af6632957108941890b8e4fb89ed287a105f9d45aae0fc85e85c63bcb7ddc9` |
| `tools/rdcuqual/QUALREP.BAT` | 3017 | `8494302d3c1076805ea84cdc2302e50826c3627eebdeb9c21753a8da2133bf32` |
| `tools/rdcuqual/RDCUQUAL.EXE` | 178494 | `428d6e14ed49b1d85c48652bb5637f896a668edf9580d0bb33b55a7f2840a709` |
| `tools/rdcuqual/RDCUQUAL.TXT` | 41112 | `f49ac0a22994797068b9c54aedfcc251393f74ecc0416aa52b5b6da08ca150c7` |
| `tools/rdcutree/RDCUTR31.EXE` | 850944 | `0d53569ab91df1b4ffa33623f72a2647505b39b4db60f2f36455d5fb0c9b39fc` |
| `tools/rdcutree/RDCUTR32.EXE` | 860160 | `2b44943de2eecb0f53e9a7a7d360fc7a9c0a6f3660f3498598c09a0f9c694b3a` |
| `tools/rdcutree/RDCUTR64.EXE` | 1166336 | `6cdf1e4da1d9ae4a0400f429714f819c120f3ed88611da054ef190c545b85550` |
| `tools/rdcutree/README.TXT` | 39517 | `88dd3e1bf06cec37dd2999de1a2e7a93a1ea03f735378a7cde4d9713bd1d6769` |

## Release 0.2.3.0

[releases/0.2.3.0/](0.2.3.0/) holds the exact files from the base download.

- Release source (rdc-usb-windows) is commit `2d1bb6d6f0689b72237548b90c9e62797c7ffb51`.
- Release scope is `noboot`.
- rdc-usb-core (xHCI) is pinned at `8695a4d6c54cc54c3123ed33fa9cf67ad5d99dfb`.
- rdc-usb-core (EHCI) is pinned at `8695a4d6c54cc54c3123ed33fa9cf67ad5d99dfb`.
- rdc-usb-function-drivers is pinned at `333708fca78d50da5364fedfbd5c6ad781c2ff07`.

GATES PASSED, WITH RERUNS AND PARTLY ON THE BUILDS BEFORE THE SIGNED DOWNLOAD.

The install suite, the upgrade rows of 64-bit Windows and one of Windows 98 SE ran on the signed download (SHA-256 `db773acb6186268008d25e241077730709f08c7d8e93a9d0bd11c94bc2a75e12`). The other upgrade rows and the stress rows ran on unsigned builds whose drivers for 32-bit Windows differ from the download's in link times and checksums only. Some rows passed only on a rerun. The install row of Windows Me passed in four of ten runs. Four runs stood still at a start, one of them before Setup ran, and two stopped after a stick was pulled during a large copy, a known limit. With 0.2.2.0 it passed in three of six; one stood still at a start before Setup ran, two stopped at the pull. Whether 0.2.3.0 makes the standstill more frequent is not known (emulator readings).

Install legs, reruns and the comparison of the files: [docs/testing/release-install-0.2.3.0.md](../docs/testing/release-install-0.2.3.0.md). The other rows: [docs/testing/release-0.2.3.0-builds-and-rows.md](../docs/testing/release-0.2.3.0-builds-and-rows.md).

Windows x64 signing certificate thumbprint `72631CD4C2BBFE8D2B9DC2128ED4F7147C363C55`.

| Download | Bytes | SHA-256 |
|---|---:|---|
| `rdc-usb-windows-0.2.3.0.zip` | 14881959 | `db773acb6186268008d25e241077730709f08c7d8e93a9d0bd11c94bc2a75e12` |
| `rdc-usb-f6-2kxp-x86-0.2.3.0.img` | 1474560 | `2d88010eb4e318c30f52f9d3799694687863210164b7f64e37c6f0217abcf082` |
| `rdc-usb-f6-xp-x64-0.2.3.0.img` | 1474560 | `ecf9ee76b564d62cb9a8f62e1c02e58122389f9ecbf11fe9d3fbaf0387c84ca3` |

Compared with snapshot 0.2.2.0: 14 unchanged, 0 added, 8 removed, 170 changed.

| Path | Bytes | SHA-256 |
|---|---:|---|
| `95/RDCUPFW.VXD` | 17185 | `f69f9af79479e3e1c8b91ccecb003668b8eb781b45072dd604a5ebf56a6eabc3` |
| `95/cm/rdcucm.sys` | 706571 | `1f8dbb9dab11106067bbc8386dd9211fcb1bef58d0ab6a102e1c7e3c882b5b56` |
| `95/cm/rdcucmw.inf` | 9812 | `da335cbe86b327275ff28ec67e3b44cf6b90184364dd9884e0326f13240d1b65` |
| `95/cm/tbnet/rdcun95.inf` | 1107 | `3f0e03a1937638988e0d5a3050ed2f005f0e18ccf909adf59532750d8e02f764` |
| `95/cm/tbnet/rdcun95.sys` | 16896 | `03a8f15ad9b38edaa7d967bf03affd79155a332324dd1392e47e042dcbcddfd8` |
| `95/rdcuehci.sys` | 283901 | `26d8c80ecc59ad295742cc181fc941cbbb91f9a65caef378c0abf6da25cd35af` |
| `95/rdcuehcw.inf` | 7620 | `8105c66694e1c9192887f2d8bc146b09b41b2e9716ed6fce1b847659546d5df5` |
| `95/rdcumsc.sys` | 271456 | `5dc15a19319d5f1923f32a558bc47efb4e51c7dc4e01f9a92194b516222a9fcb` |
| `95/rdcumscw.inf` | 4744 | `18c38262c0f0963bff8dfd983a2dd4cbcafb867b1be650f911c029c2c849f788` |
| `95/rdcumsio.pdr` | 15779 | `96f15ded3fb639dbf3dcfbfbdeeecc47ad1f5637802217286557f554898cc80f` |
| `95/rdcumsiw.inf` | 1034 | `233633d2c0cfafac01b4c7927b249401a0f500d8e565051630915798ea1c4242` |
| `95/rdcupg.dll` | 8544 | `f87bc68fa3e044ce7a84229ee189c327a8ff30c81e0770b26274ff82e3689f3f` |
| `95/rdcuusbd.sys` | 7168 | `fd0168dd226f8ef19cba133a692676ea41dfb42c7a129058b71a34db0c4defcd` |
| `95/rdcuxhci.sys` | 648589 | `6ddce05a096ebb51d6166eaac4a04a6a2f71572da2c3eb01fd3052d147ca2d3c` |
| `95/rdcuxhcw.inf` | 26924 | `91bfbeee6509aa32902ae23a20103333d9f2e4bddf767eace02849522628de6d` |
| `98-me/RDCUMSBT.TXT` | 392 | `a6160a3362a9208527eabc51c5a0e6e6730a735bcec934e811b6552274f35a00` |
| `98-me/cm/RDCUPFW.VXD` | 17185 | `f69f9af79479e3e1c8b91ccecb003668b8eb781b45072dd604a5ebf56a6eabc3` |
| `98-me/cm/rdcucm.inf` | 17593 | `a8766023b3b3de407a06e84e981ce759a590b9f92b61339280ea22a2e4daf7a4` |
| `98-me/cm/rdcucm.sys` | 706571 | `1f8dbb9dab11106067bbc8386dd9211fcb1bef58d0ab6a102e1c7e3c882b5b56` |
| `98-me/cm/tbnet/rdcunet.inf` | 5624 | `fee01a2b965aced4f7cc174193f6b6190b45efb1d6a1836e5246a8d765fa866b` |
| `98-me/cm/tbnet/rdcunet.sys` | 23212 | `b235868304dfed361850b70152c18943f56329e64b853ab88e3178df1e95a0e6` |
| `98-me/fe/rdcuxhci.inf` | 49132 | `b8c9cd4df832570dbcac1bedc9a16858e523e53e10b0052b3e924336b54282e4` |
| `98-me/rdcuas.inf` | 5968 | `4297ecd618c3e8014854a9fa913d55c407ac47afad984782bb1b3a93dd54d6fc` |
| `98-me/rdcuas.sys` | 204224 | `58267ee74d787d5cf8e5b8cb58719b843db9047d44847fa2e0684b0578448cc0` |
| `98-me/rdcuasio.inf` | 1871 | `9f586014aefb7aca9abff3b95d663a7b13973b2d4bcd5037f120af6ba94cdcb2` |
| `98-me/rdcuasio.pdr` | 7869 | `7e362645a0b1d74c1dfb307cf41bff05362773b9b8440b9a50352c007e7e11f9` |
| `98-me/rdcuehci.inf` | 7527 | `0c9828bb4caec6d33d2ca8d707fdf8af206352a0f17302cce96000741ec0eb5d` |
| `98-me/rdcuehci.sys` | 283901 | `26d8c80ecc59ad295742cc181fc941cbbb91f9a65caef378c0abf6da25cd35af` |
| `98-me/rdcumsc.inf` | 3899 | `2f9357d46b4ec18f79802db93796bbf95fe90384aca491d70ee9a3e6c8d34d71` |
| `98-me/rdcumsc.sys` | 271456 | `8460f8073d5dc132704fa3a18243274a44dee858d91a0f47ddaf1ad3793a7698` |
| `98-me/rdcumsio.inf` | 1921 | `d630b29da7342c2fb705fe43f6fb1b348a8d7658e907a41bb7dcbe5374e95fa2` |
| `98-me/rdcumsio.pdr` | 15779 | `96f15ded3fb639dbf3dcfbfbdeeecc47ad1f5637802217286557f554898cc80f` |
| `98-me/rdcuxhci.inf` | 49617 | `1b06635f448f079065c261f111e64689e6b01589014481f15348c5c511f2cce2` |
| `98-me/rdcuxhci.sys` | 648589 | `6ddce05a096ebb51d6166eaac4a04a6a2f71572da2c3eb01fd3052d147ca2d3c` |
| `INSTALL.BAT` | 6328 | `f85a4a692135c47e1ec2b864bf94a731b2a1dd159824573e7e2dfac8b254e4b6` |
| `INTEGRATE.TXT` | 11809 | `5b1c70b0d773bb9b667f16c354bc3037433ddf548feaaa586ed42af95c786166` |
| `LICENSE` | 18431 | `189b1af95d661151e054cea10c91b3d754e4de4d3fecfb074c1fb29476f7167b` |
| `LICENSE-docs.md` | 2752 | `0d80b1bc69363ea26a544b8f0b0d46539b90ffbd50894b098358381ee59968a1` |
| `SETTINGS.TXT` | 38808 | `8845f847df4b32526e0314650378cf343bde2c5d9509233a62a1c972e1102c8b` |
| `SETUP.EXE` | 78336 | `77dde041c26f5f7c29e2798a888ff0cd54e4197337e4c0a58f8f0d2351c82fe8` |
| `SHA256.TXT` | 17017 | `f4e3750d165d1e3950a46f74d474de5b38ece7839a35c9a3c427dd3d3067d27b` |
| `USBDRV/audio/95/rdcuau95.inf` | 1085 | `3c76274895dcfe492cc87f95306a7eb8291013d59065ef3476bd1f4cf0a99d1c` |
| `USBDRV/audio/95/rdcuaud.sys` | 134848 | `15e54a4c48efec2e9faa27e4e74ae3c95ad7c6d84e97f7b3706dc28fab75cfbf` |
| `USBDRV/audio/98-me/rdcuaud.inf` | 11763 | `5dc600d2c703467f04f3b7dc28af79f8e59fe01ed8d8f86d10a16a5540b54a3f` |
| `USBDRV/audio/98-me/rdcuaud.sys` | 134848 | `7c034427c1ba9b7f686f900b177a20838694e079a021fc672ce3c4a53cea6439` |
| `USBDRV/audio/nt-x64/rdcuaud.cat` | 2377 | `2c18859387b5d807d5839b1310eea810e7dae355346d9f9b882b737c305e0233` |
| `USBDRV/audio/nt-x64/rdcuaud.inf` | 11763 | `5dc600d2c703467f04f3b7dc28af79f8e59fe01ed8d8f86d10a16a5540b54a3f` |
| `USBDRV/audio/nt-x64/rdcuaud.sys` | 173128 | `cfc0b348a0fa2e0b3bfb08209ad12069b2d0e239a738b34a63e029733a06d87e` |
| `USBDRV/audio/nt-x86/rdcuaud.inf` | 11763 | `5dc600d2c703467f04f3b7dc28af79f8e59fe01ed8d8f86d10a16a5540b54a3f` |
| `USBDRV/audio/nt-x86/rdcuaud.sys` | 134848 | `7c034427c1ba9b7f686f900b177a20838694e079a021fc672ce3c4a53cea6439` |
| `USBDRV/audio/nt3-4/rdcuaud.sys` | 134848 | `15e54a4c48efec2e9faa27e4e74ae3c95ad7c6d84e97f7b3706dc28fab75cfbf` |
| `USBDRV/audio/nt3-4/rdcuauwn.inf` | 1074 | `c1514d8395398b61f99a862bc1e71fef3d03c0506f845a7acbdcb9ebfdb904af` |
| `USBDRV/cdc/nt-x64/rdcucdc.inf` | 9625 | `8a56532e7eb648da1f216a478abbd80feb1daeb2e8a4e2e4c30d52819b4fd62b` |
| `USBDRV/cdc/nt-x86/rdcucdc.inf` | 9625 | `8a56532e7eb648da1f216a478abbd80feb1daeb2e8a4e2e4c30d52819b4fd62b` |
| `USBDRV/cdc/nt-x86/rdcucdcm.inf` | 8450 | `7b617a8002694deb18c39a50a26fc21bfd422c0e912020a1655e5a192db55a1f` |
| `USBDRV/floppy/98-me/rdcuflp9.inf` | 1332 | `a853dc0bf56da511fcccb8e55a574c7384a513cbcd977f5c44be33cb46680e49` |
| `USBDRV/floppy/98-me/rdcuflpm.inf` | 1240 | `b7312d1767d68197da83d5d333589d6f420b716d1cde7eb95e494f5235dcddd0` |
| `USBDRV/hid/95/hidclass.sys` | 65088 | `f2ee6200d584fce2f5aef055c1f1259e8763728f24fd95ad59e4596f9c725530` |
| `USBDRV/hid/95/rdcuhdu.inf` | 3624 | `2d2c367f6bcb4f624654da6c58c89e3e8fa32b420a09ada222f3e1475e1946e0` |
| `USBDRV/hid/95/rdcuhdu.sys` | 57536 | `6a2ddc222e5e7df723c7678d61d2ff0ca8280b74ef01ece1d478e64cd96af9ec` |
| `USBDRV/hid/nt3-4/hidclass.sys` | 65088 | `f2ee6200d584fce2f5aef055c1f1259e8763728f24fd95ad59e4596f9c725530` |
| `USBDRV/hid/nt3-4/rdcuhdu.inf` | 3624 | `2d2c367f6bcb4f624654da6c58c89e3e8fa32b420a09ada222f3e1475e1946e0` |
| `USBDRV/hid/nt3-4/rdcuhdu.sys` | 57536 | `6a2ddc222e5e7df723c7678d61d2ff0ca8280b74ef01ece1d478e64cd96af9ec` |
| `USBDRV/midi/95/rdcumd95.inf` | 642 | `412775541b6b8b5a010dfa40b2357c8813f55534007768b6879111e45c6fa9e1` |
| `USBDRV/midi/95/rdcumidi.sys` | 58944 | `1592bdc68c7a3af759e4bd5985e3d872da56330b8468c151e4365512c0147b9d` |
| `USBDRV/midi/98-me/rdcumidi.inf` | 5356 | `247a43b6c5e3f42b1cc64fab050a5aa3379910593dda049c4249e17dde1cda9e` |
| `USBDRV/midi/98-me/rdcumidi.sys` | 58944 | `7667fef3e17cdd6ff43048d780ef97b8e7b425642a3b21d8c7930e51c64a133f` |
| `USBDRV/midi/nt-x64/rdcumidi.cat` | 2381 | `f3ad380fe9c74127f1adf12ad2cc3866872ef62612ad6ab77792bf7e6608b9d4` |
| `USBDRV/midi/nt-x64/rdcumidi.inf` | 5356 | `247a43b6c5e3f42b1cc64fab050a5aa3379910593dda049c4249e17dde1cda9e` |
| `USBDRV/midi/nt-x64/rdcumidi.sys` | 71752 | `21593b182573bc7b626dc2724900255dc3e2e0e6353097a42b9f6b9b22e6ec89` |
| `USBDRV/midi/nt-x86/rdcumidi.inf` | 5356 | `247a43b6c5e3f42b1cc64fab050a5aa3379910593dda049c4249e17dde1cda9e` |
| `USBDRV/midi/nt-x86/rdcumidi.sys` | 58944 | `7667fef3e17cdd6ff43048d780ef97b8e7b425642a3b21d8c7930e51c64a133f` |
| `USBDRV/midi/nt3-4/rdcumdwn.inf` | 686 | `a6a68fd88445d78327902cbd688afc152cb224e033d084c0edf337466b4536a8` |
| `USBDRV/midi/nt3-4/rdcumidi.sys` | 58944 | `1592bdc68c7a3af759e4bd5985e3d872da56330b8468c151e4365512c0147b9d` |
| `USBDRV/network/nt-x64/rdcurnds.inf` | 2873 | `2c8c80a022ba502a0b77aa2d59ac6ce9af75694d4c2c56ad8615c3ed6da9fa4c` |
| `USBDRV/network/nt-x86/rdcurnds.inf` | 2873 | `2c8c80a022ba502a0b77aa2d59ac6ce9af75694d4c2c56ad8615c3ed6da9fa4c` |
| `USBDRV/printer/95/rdcuprmn.dll` | 28672 | `bc9d6f157f7df46c3312b69ac77cca50f1e8ff0bcdc955e5ad86a86ab6b312c4` |
| `USBDRV/printer/95/rdcuprn.sys` | 48000 | `e5de6f9f729b4215edc8a1139598d72b18680d38b3b43ce6c9fb955c02aec70c` |
| `USBDRV/printer/95/rdcuprnw.inf` | 1348 | `fb63b241c021d981b1b635fcfdacb7be3caad2f5ff4354a4db1c37be16f3ca86` |
| `USBDRV/printer/98-me/rdcuprmn.dll` | 28672 | `8b23718fbbd26f4cde3f0257cfc9b240e497a154a8646ec2970e7e2d8a07c166` |
| `USBDRV/printer/98-me/rdcuprn.inf` | 2655 | `3a77fa33b48d120c20e696902e5be838e2e789d3c40f4797244c9d22c9cd19cb` |
| `USBDRV/printer/98-me/rdcuprn.sys` | 48000 | `542e199f347d4ed3cc5f3d3e7d6cffcfb18b63cbf80c633d3c6a3bb51dc06d08` |
| `USBDRV/printer/98-me/rdcuprnm.inf` | 1114 | `f9bdc2e7f4c1c13aa4e403965f8d2b01a080d456f70336e3743ec35efd2c3b3f` |
| `USBDRV/printer/nt3-4/rdcuprmn.dll` | 28672 | `bc9d6f157f7df46c3312b69ac77cca50f1e8ff0bcdc955e5ad86a86ab6b312c4` |
| `USBDRV/printer/nt3-4/rdcuprn.sys` | 48000 | `e5de6f9f729b4215edc8a1139598d72b18680d38b3b43ce6c9fb955c02aec70c` |
| `USBDRV/printer/nt3-4/rdcuprnw.inf` | 1348 | `fb63b241c021d981b1b635fcfdacb7be3caad2f5ff4354a4db1c37be16f3ca86` |
| `USBDRV/ptp/98-me/rdcuptpm.inf` | 1965 | `fb7fdb2c5d837f8f90825e0c145625b471839d98eca05b0932d392a4c7f28a22` |
| `USBDRV/rdc-usb-function-drivers.cer` | 936 | `f1184b06ba9b03804bcb20a1df0a4519831e3a20f03524665face9be7fdd1904` |
| `USBDRV/serial/95/rdcuser.sys` | 127840 | `42f574512f2140b1a18aa6d31a2d59bea9418e170776c7c964f509982a1d5d9d` |
| `USBDRV/serial/95/rdcuserw.inf` | 10152 | `4d77bc316f07eae0eaf3ce4a84251160233454eb56e5e9129c9d7e8b1415663d` |
| `USBDRV/serial/95/rdcusrpd.vxd` | 6821 | `8c9d9b408ff92847b9cbba03f7914c54d4d942775e3c8e155591ffa5f5263580` |
| `USBDRV/serial/98-me/rdcuser.sys` | 127840 | `8613757048829dbe9003a2b1aa5f22c2dc48e72a1f9b96e0eb52565b244d590b` |
| `USBDRV/serial/98-me/rdcuser9.inf` | 15072 | `1c19e65142d159c2a0d4c73fdff18251882a58a4b2ed407f6429e5a9c2790ba6` |
| `USBDRV/serial/98-me/rdcusrpd.vxd` | 6821 | `8c9d9b408ff92847b9cbba03f7914c54d4d942775e3c8e155591ffa5f5263580` |
| `USBDRV/serial/nt-x64/rdcuser.cat` | 2703 | `bbbeb8f40b4519464573ce87b26c62055e9877cd7602aa18561428a15d384bdf` |
| `USBDRV/serial/nt-x64/rdcuser.sys` | 142920 | `2b9819f0ad87b71f377a3cdac7e78d68da138292b0c8f4fef821c9a29a2b8838` |
| `USBDRV/serial/nt-x64/rdcuser2.inf` | 3404 | `fc05adf947a86936477d4194578c61fe513467a84297d69387e7ae0e89fe1202` |
| `USBDRV/serial/nt-x64/rdcuserc.inf` | 1602 | `e6a478c7fbff8d9cae3eaaaad8eeaf5f75c2db8c87d670e660a361b51afc5265` |
| `USBDRV/serial/nt-x86/rdcuser.sys` | 127840 | `8613757048829dbe9003a2b1aa5f22c2dc48e72a1f9b96e0eb52565b244d590b` |
| `USBDRV/serial/nt-x86/rdcuser2.inf` | 3404 | `fc05adf947a86936477d4194578c61fe513467a84297d69387e7ae0e89fe1202` |
| `USBDRV/serial/nt-x86/rdcuserc.inf` | 1602 | `e6a478c7fbff8d9cae3eaaaad8eeaf5f75c2db8c87d670e660a361b51afc5265` |
| `USBDRV/serial/nt3-4/rdcuser.sys` | 127840 | `42f574512f2140b1a18aa6d31a2d59bea9418e170776c7c964f509982a1d5d9d` |
| `USBDRV/serial/nt3-4/rdcuserw.inf` | 10200 | `c19dbc14c2d4ef8c4e5711590c2fcd59ddeaa9308ece11d40abaedd68583c68c` |
| `USBDRV/storage/98-me/rdcumsc.sys` | 271456 | `8460f8073d5dc132704fa3a18243274a44dee858d91a0f47ddaf1ad3793a7698` |
| `USBDRV/storage/98-me/rdcurtsm.inf` | 2692 | `1d2819c5782a74779214768c2ede57752c5b9fbd66b347a6c8e8548fc3aeef64` |
| `USBDRV/test/uac1/98-me/README.TXT` | 1330 | `7a6ee9402a5f10010a28c92a88599a5fd7bb9ec3bf2fbb9151b38134553f006c` |
| `USBDRV/test/uac1/98-me/rdcuuac1.inf` | 4085 | `e4ab9cdc5c2477a2a70e877c440321813e3da3c6628a0ab52891cc701f8e74b2` |
| `USBDRV/test/uac1/98-me/rdcuuac1.sys` | 68928 | `6c06ae1481d71cc2bcf3bfd12bf490d1ae4ededdb8e162b59d6a0b2c961dead3` |
| `USBDRV/video/98-me/rdcucam.exe` | 28672 | `c0e62e2c4f07fda850e2653f42a902a9a6b814c2ff66f03515531d373222321b` |
| `USBDRV/video/98-me/rdcuvdu.inf` | 4464 | `67b21d3412be141be6545fb117b0b747f8169bca0767d615de68a3cd77382a7b` |
| `USBDRV/video/98-me/rdcuvdu.sys` | 66016 | `712ffe05f8a4080706bc63133c6407142de9931776ce1c51d02e721da42bffaa` |
| `USBDRV/video/nt-x86/rdcucam.exe` | 28672 | `c0e62e2c4f07fda850e2653f42a902a9a6b814c2ff66f03515531d373222321b` |
| `USBDRV/video/nt-x86/rdcuvdu.inf` | 4464 | `67b21d3412be141be6545fb117b0b747f8169bca0767d615de68a3cd77382a7b` |
| `USBDRV/video/nt-x86/rdcuvdu.sys` | 66016 | `712ffe05f8a4080706bc63133c6407142de9931776ce1c51d02e721da42bffaa` |
| `nt-x64/cm/rdcucm.cat` | 2358 | `4965d452e7ea3869fdf575d31c9b5a4ba54f714df4ff31014bf4ba228301f754` |
| `nt-x64/cm/rdcucm.inf` | 13286 | `f5de127f2111f5dea7641834c25bfbac1a235eb8fd06d9374ea11005f57b4ff2` |
| `nt-x64/cm/rdcucm.sys` | 727096 | `4b980847a24747c0baad7e9a0d94c37de5388378e15158217deb0288f2a5e961` |
| `nt-x64/cm/rdcucmf.cat` | 2360 | `fa4b4be8daa8a2c123c77943eaf5e4bc22d9cb6d6e1e16e53e308c7875d76305` |
| `nt-x64/cm/rdcucmf.inx` | 10499 | `cfe24b28a017e28748445034101a37eeecf1eddf0ad1bb8d668ed94250d345d0` |
| `nt-x64/cm/tbnet/rdcunet.cat` | 2694 | `e447843678d4c9449908637759c4dcc888b0c06e6fd71d14215c863fc0ef54aa` |
| `nt-x64/cm/tbnet/rdcunet.inf` | 3679 | `b18a9aef833ddfbd7833546ad6baf4a3c8af622fb06c48ac4639baeea6e9385f` |
| `nt-x64/cm/tbnet/rdcunet.sys` | 25144 | `6d13fd205e56827a5d95db810d0bcc7d728174b9855d6fdaff8f93747265e8d1` |
| `nt-x64/cm/tbnet/rdcunet6.sys` | 25144 | `149c3f9453e00cce688152df5fb1147d13801927058d1cf729e5aa2f558f9c12` |
| `nt-x64/rdcuas.cat` | 2373 | `118007db927363a3008d1fec929a2b05640f89a65940bfea0c13ac98f5a08ba7` |
| `nt-x64/rdcuas.inf` | 5968 | `4297ecd618c3e8014854a9fa913d55c407ac47afad984782bb1b3a93dd54d6fc` |
| `nt-x64/rdcuas.sys` | 144968 | `595c6490f84c96f65421bb09a452b02fd7fdca743c5a8be49a7dac5faabc2c92` |
| `nt-x64/rdcuflpn.inf` | 1291 | `2bf857ac9960493341b0104f3242700251710a6935b61cd5657916b362508032` |
| `nt-x64/rdcutest.cer` | 926 | `c7b3709529cb8defea354bed49969bb1df6928ad1e128662eb40e70c262b0fff` |
| `nt-x64/rdcuxhci.cat` | 2366 | `5d9a48b4ace2b1e3aaf4790eb47365ed87dbfcb8ada3743ab1d6b6630557f342` |
| `nt-x64/rdcuxhci.inf` | 12698 | `85a176e84dc2a2ede42293a4b1de21f0c9223a5aadaec576e7a1f5323cbfe62b` |
| `nt-x64/rdcuxhci.sys` | 733240 | `b3a7eee34d5d715b823a3101c64622ab676df4a3f99a7b9b6229983ff47e4798` |
| `nt-x64/txtsetup.oem` | 2646 | `1b222a7e42a6a9a5c25e9b7b293b66701c14f06957a32de4c76333bac1bac8d0` |
| `nt-x86/cm/RDCUPFW.SYS` | 13724 | `94475a52d1c7ad6a9a4feeaaef7621041a5501d94e85c13f9d9edc813cf79450` |
| `nt-x86/cm/rdcucm.inf` | 17593 | `a8766023b3b3de407a06e84e981ce759a590b9f92b61339280ea22a2e4daf7a4` |
| `nt-x86/cm/rdcucm.sys` | 706571 | `1f8dbb9dab11106067bbc8386dd9211fcb1bef58d0ab6a102e1c7e3c882b5b56` |
| `nt-x86/cm/rdcucmf.inx` | 11569 | `57db09386a9b3d0a51ff2862bf887fb6ad498dae3416e3069709d76f520039bc` |
| `nt-x86/cm/rdcuhlpr.sys` | 6912 | `1eeade7a39a9a8a24dbd8f832fa2a49799a2ed631e61b17d166cb6c07ab06efe` |
| `nt-x86/cm/tbnet/rdcunet.inf` | 5624 | `fee01a2b965aced4f7cc174193f6b6190b45efb1d6a1836e5246a8d765fa866b` |
| `nt-x86/cm/tbnet/rdcunet.sys` | 23212 | `b235868304dfed361850b70152c18943f56329e64b853ab88e3178df1e95a0e6` |
| `nt-x86/cm/tbnet/rdcunet6.sys` | 18432 | `c8380ac428535529ada45556e228a0a94dc0d4d8caa790ce48d9fc6d606642aa` |
| `nt-x86/rdcuas.inf` | 5968 | `4297ecd618c3e8014854a9fa913d55c407ac47afad984782bb1b3a93dd54d6fc` |
| `nt-x86/rdcuas.sys` | 204224 | `58267ee74d787d5cf8e5b8cb58719b843db9047d44847fa2e0684b0578448cc0` |
| `nt-x86/rdcuehci.inf` | 7527 | `0c9828bb4caec6d33d2ca8d707fdf8af206352a0f17302cce96000741ec0eb5d` |
| `nt-x86/rdcuehci.sys` | 283901 | `26d8c80ecc59ad295742cc181fc941cbbb91f9a65caef378c0abf6da25cd35af` |
| `nt-x86/rdcuflpn.inf` | 1291 | `2bf857ac9960493341b0104f3242700251710a6935b61cd5657916b362508032` |
| `nt-x86/rdcuhlpr.sys` | 6912 | `1eeade7a39a9a8a24dbd8f832fa2a49799a2ed631e61b17d166cb6c07ab06efe` |
| `nt-x86/rdcuxhci.inf` | 49617 | `1b06635f448f079065c261f111e64689e6b01589014481f15348c5c511f2cce2` |
| `nt-x86/rdcuxhci.sys` | 648589 | `6ddce05a096ebb51d6166eaac4a04a6a2f71572da2c3eb01fd3052d147ca2d3c` |
| `nt-x86/txtsetup.oem` | 7275 | `1a67558cb5bd44270f57dfbe8ab084340251e6e94d19346bc276000757eea410` |
| `nt3-4/cm/rdcucm.sys` | 706571 | `1f8dbb9dab11106067bbc8386dd9211fcb1bef58d0ab6a102e1c7e3c882b5b56` |
| `nt3-4/cm/rdcucmf.inx` | 11569 | `57db09386a9b3d0a51ff2862bf887fb6ad498dae3416e3069709d76f520039bc` |
| `nt3-4/cm/rdcucmw.inf` | 9812 | `da335cbe86b327275ff28ec67e3b44cf6b90184364dd9884e0326f13240d1b65` |
| `nt3-4/cm/tbnet/nt31/oemsetup.inf` | 15025 | `3f16dc43e83e979167933b2c9a43cf4d65949fb220a44e993b6d27350bb479b9` |
| `nt3-4/cm/tbnet/nt31/rdcun31.sys` | 19580 | `870959b2bbac5c73a242e2d0303902f0aad7c68b015d5ed5b2a619c244f64cc2` |
| `nt3-4/cm/tbnet/oemsetup.inf` | 12957 | `1682c5a68c0a65c1de49901ea85af0586dc2eafc21264fd10c07b9c1ac8c4230` |
| `nt3-4/cm/tbnet/rdcunet.sys` | 17920 | `53b0ab366868c89d19afae1782d5df4ae423a63c1a0761593a1a7330ba183fb3` |
| `nt3-4/rdcuehci.sys` | 283901 | `26d8c80ecc59ad295742cc181fc941cbbb91f9a65caef378c0abf6da25cd35af` |
| `nt3-4/rdcuehcw.inf` | 7620 | `8105c66694e1c9192887f2d8bc146b09b41b2e9716ed6fce1b847659546d5df5` |
| `nt3-4/rdcumsc.sys` | 271456 | `5dc15a19319d5f1923f32a558bc47efb4e51c7dc4e01f9a92194b516222a9fcb` |
| `nt3-4/rdcumscw.inf` | 4744 | `18c38262c0f0963bff8dfd983a2dd4cbcafb867b1be650f911c029c2c849f788` |
| `nt3-4/rdcuusbd.sys` | 7168 | `fd0168dd226f8ef19cba133a692676ea41dfb42c7a129058b71a34db0c4defcd` |
| `nt3-4/rdcuxhci.sys` | 648589 | `6ddce05a096ebb51d6166eaac4a04a6a2f71572da2c3eb01fd3052d147ca2d3c` |
| `nt3-4/rdcuxhcw.inf` | 26924 | `91bfbeee6509aa32902ae23a20103333d9f2e4bddf767eace02849522628de6d` |
| `readme.txt` | 32106 | `dfa46b8cb3407ad31924ff71df6899d2cadfb1a6415dda73f70fa985d85bfca2` |
| `tools/rdcuinst/RDCUDI.EXE` | 19574 | `e598a46dda675be525034896b018a32c976c0cf2a065e755f602c5018cd63e1e` |
| `tools/rdcuinst/RDCUFIN.EXE` | 724992 | `167ae654df569613d8300d54bd79f95327b3ac124ad6440a88b62770e4b15408` |
| `tools/rdcuinst/RDCUFN64.EXE` | 1110528 | `e531ec5ea8ec83fbe3fff49dd772c3465c6dca596c4459199b926fd30a678727` |
| `tools/rdcuinst/RDCUIN64.EXE` | 1861120 | `051bcc4e69ff68618e465a2439490b04d68c0db6b9fb0a438fdf87654236e235` |
| `tools/rdcuinst/RDCUINST.EXE` | 1187328 | `8812c6dbb59f1a314248827d6abd7a44f9a366908c7c8180efb29e068a8a801f` |
| `tools/rdcuinst/RDCUSC64.EXE` | 1829888 | `5d95505f2a27ae9c128b72a2ce48bb8ae69653ad6460e10176f1476f9f007fe5` |
| `tools/rdcuinst/RDCUSCR.EXE` | 1166336 | `71467df646be8b43d59da5e155b04518642a3fc447313fa883de6468c71b69e2` |
| `tools/rdcuinst/RDCUWIZ.EXE` | 1306624 | `2a7aa2b5de9f9d43e60d2b89433e34a614f1abee0f93ef4e738945706c267d09` |
| `tools/rdcuinst/RDCUWZ31.EXE` | 1308160 | `a87aca0b48073fce1ea1450e38b1da082227e1a910e70cbdeebd05e7be7bc8f7` |
| `tools/rdcuinst/RDCUWZ64.EXE` | 2002944 | `94c3213bcaa2f3835a5756b31e16bfb1e1cd2d947b6499632d6acea2b1b7c3b2` |
| `tools/rdcuinst/README.TXT` | 50477 | `8c16faa276abd96b61f58f304106f85b83610f675d5af5a746f17082a6332312` |
| `tools/rdcumark/RDCUMARK.EXE` | 188416 | `bb9f5e9f0193484ea37e7eb7cada8a456d722318b9d88872f072238efe725f2d` |
| `tools/rdcumark/RDCUMK64.EXE` | 220160 | `c0eab2d619e585264258aabf7aa08fab4295f720a21789092ef7bf85f44642f8` |
| `tools/rdcumark/README.TXT` | 4609 | `88af6632957108941890b8e4fb89ed287a105f9d45aae0fc85e85c63bcb7ddc9` |
| `tools/rdcuqual/QUALREP.BAT` | 3017 | `8494302d3c1076805ea84cdc2302e50826c3627eebdeb9c21753a8da2133bf32` |
| `tools/rdcuqual/RDCUQUAL.EXE` | 178494 | `f80afba43aa931188b751b572c2338f52b746e0b514eb1279a9b2689c5fa0645` |
| `tools/rdcuqual/RDCUQUAL.TXT` | 41112 | `f49ac0a22994797068b9c54aedfcc251393f74ecc0416aa52b5b6da08ca150c7` |
| `tools/rdcutree/RDCUTR31.EXE` | 852480 | `52956291f8901b4b2dfae5033d6092f12935c0f516a38720ed4df2c2c403bc1a` |
| `tools/rdcutree/RDCUTR32.EXE` | 864256 | `e798d0e5d61fdb39e2a895e0e987f1cb5117ec50ab8db37c821b6f3703366dc1` |
| `tools/rdcutree/RDCUTR64.EXE` | 1168384 | `5fca91934e5b4fb9dbe9102f367898c33671e56b06cd34cb38c1e742c413df05` |
| `tools/rdcutree/README.TXT` | 39517 | `88dd3e1bf06cec37dd2999de1a2e7a93a1ea03f735378a7cde4d9713bd1d6769` |

## Release 0.2.4.0

[releases/0.2.4.0/](0.2.4.0/) holds the exact files from the base download.

- Release source (rdc-usb-windows): the Git trees `docs/using` `c45eb722c55fdbed952f96f82da84d5896be142f`, `scripts` `368c79e84af8eb44dceecc376a73be421f261309`, `src` `f7ff028b1de30b3c340f0ee77c8619a77390df57`.
- Release scope is `noboot`.
- rdc-usb-core (xHCI) is pinned at `ab0877b0b7f7fbc1d6bc427bc82669e53bcb8aa2`.
- rdc-usb-core (EHCI) is pinned at `ab0877b0b7f7fbc1d6bc427bc82669e53bcb8aa2`.
- rdc-usb-function-drivers is pinned at `83db611a54bd160e4b14c36ecee82da6d407c5e7`.

GATES PASSED, WITH RERUNS AND PARTLY ON FILES BEFORE THE SIGNED DOWNLOAD.

The install and upgrade rows of 64-bit Windows and Windows Setup with the two F6 images ran on the signed download (SHA-256 `c44325fd79a3bec4659b9fec8752db9d5192ee8847d0b6128da2b0a47873b86e`). The rows of Windows 95, 98 SE, ME, 2000, XP, NT 3.1 and NT 4.0 ran on the same files before the signing, which changes 64-bit files only. The other rows ran on a first package of this release, which differs in one function of `rdcuxhci.sys`, and on the unsigned builds before it. Windows ME: starts and power-offs that stand still are counted, with 0.2.3.0 beside them.

Install legs and the comparison of the files: [docs/testing/release-install-0.2.4.0.md](../docs/testing/release-install-0.2.4.0.md). The other rows: [docs/testing/release-0.2.4.0-builds-and-rows.md](../docs/testing/release-0.2.4.0-builds-and-rows.md).

Windows x64 signing certificate thumbprint `72631CD4C2BBFE8D2B9DC2128ED4F7147C363C55`.

| Download | Bytes | SHA-256 |
|---|---:|---|
| `rdc-usb-windows-0.2.4.0.zip` | 15029578 | `c44325fd79a3bec4659b9fec8752db9d5192ee8847d0b6128da2b0a47873b86e` |
| `rdc-usb-f6-2kxp-x86-0.2.4.0.img` | 1474560 | `978c8d44cc1f7da4314b97d7f00cc5ad620c09f3915c615cc548cf0867ba1025` |
| `rdc-usb-f6-xp-x64-0.2.4.0.img` | 1474560 | `32837fed4aedd5027dc5092e77bc12f05060d4ff24d167084eb1389cfcae9e64` |

Compared with snapshot 0.2.3.0: 12 unchanged, 0 added, 0 removed, 172 changed.

| Path | Bytes | SHA-256 |
|---|---:|---|
| `95/RDCUPFW.VXD` | 17717 | `c74d9d42d3cb53262b3867256c05f8db04ce747fe9443c9fd6c12c098b6a6e06` |
| `95/cm/rdcucm.sys` | 709867 | `7474304bb8c6c2f03d4a0d812421dd58ffa810275a7dca01543f02e6fc5a445f` |
| `95/cm/rdcucmw.inf` | 9812 | `81690720086aa7f0ed75e9e449f8dfaf1233fad0753256313b7c8e646a1ed6a0` |
| `95/cm/tbnet/rdcun95.inf` | 1107 | `571f84132ee250240c9fc6ea087e6a269388846978056035b5c58a142930a757` |
| `95/cm/tbnet/rdcun95.sys` | 18432 | `08864c1d1fafd389f54e0109c91b7354e43038d4192cf5ce8b322d261c9cffc0` |
| `95/rdcuehci.sys` | 288221 | `91f1c6e75c70f7ed988dde4626da789d84fbe254f7333a30de8cd4765c82f020` |
| `95/rdcuehcw.inf` | 7709 | `d223e137ba08a963a5e0ef1c9b3b0d77c5267d2d6ef2023bdbcf1d260a9b6a62` |
| `95/rdcumsc.sys` | 271808 | `17adda086ad8f388ca94370565616bfb4334bd43209fbc636c8a0264f1299728` |
| `95/rdcumscw.inf` | 4744 | `7991e260649953aa4d3d82683114438c8dcb6ba5ed651d0ad324934ba91685d4` |
| `95/rdcumsio.pdr` | 15779 | `552d878b0bd8dedd3e91a83b502c68cbd5d62cb3e65a8ecc21ad150df2b74de1` |
| `95/rdcumsiw.inf` | 1034 | `2338d41de4961dc2c90e0bb5ed6da7f10dd8deb04bb93d62bbbcaffb40ed1b18` |
| `95/rdcupg.dll` | 9100 | `86b54a86ffc6e2e1cc62c29d94c3eb45fc5df8a978c9945306ce8bfe74b17043` |
| `95/rdcuusbd.sys` | 7168 | `3005e2f7b5d5fd18164e2b84d72285dde2ab0353ceb8bef1d683e0aadd2a2a86` |
| `95/rdcuxhci.sys` | 652285 | `1c0865e9e4f7c7fdb005364f0d3c3e2d57c2c603bc27a41ed9c90807802df359` |
| `95/rdcuxhcw.inf` | 26924 | `c7463072c8e8dcd8a2f75aab2bdbd41dcf423b7d97a9a2d1a01870d1f204599e` |
| `98-me/RDCUMSBT.TXT` | 392 | `82356161cee64970246a6ef2abbd09274e8acd7018a13b2b95714caa5bdca36f` |
| `98-me/cm/RDCUPFW.VXD` | 17717 | `c74d9d42d3cb53262b3867256c05f8db04ce747fe9443c9fd6c12c098b6a6e06` |
| `98-me/cm/rdcucm.inf` | 17593 | `348ca73aeb40bcdbee8902ff3fb604f529bbf13e23a4c9587d2b085b8cf83926` |
| `98-me/cm/rdcucm.sys` | 709867 | `7474304bb8c6c2f03d4a0d812421dd58ffa810275a7dca01543f02e6fc5a445f` |
| `98-me/cm/tbnet/rdcunet.inf` | 5624 | `9edf2e1704d562a21c05b77de7d0eb34fcca4b86a240cb9226ba310a5b16f128` |
| `98-me/cm/tbnet/rdcunet.sys` | 24268 | `b095413c6e5b1b267c638fbd4a4e0f8d9e010b088393d5d274c2fd00350cd846` |
| `98-me/fe/rdcuxhci.inf` | 49132 | `88a1c192df12ce99b711951a690ab4e5aeed767ca9b8011616a5acfda5f8e26f` |
| `98-me/rdcuas.inf` | 5968 | `dc57f9558d78b5324d67a672dda16640fec595de49755f8c0dc990bcfc4a8e09` |
| `98-me/rdcuas.sys` | 204608 | `79463d9e86231e0c9878917d02aa17730c15abc7f6e21e5c66628a437dcd4be4` |
| `98-me/rdcuasio.inf` | 1871 | `498859b548dbcee76510dfcf1994cdc5ac2bb8bf118e61667fac675b81e00911` |
| `98-me/rdcuasio.pdr` | 7869 | `01d8d521619bc0135bbde4c7df7377abdff6fffcf7849be52c6551816ab6b717` |
| `98-me/rdcuehci.inf` | 7571 | `3df2b1c67f6ab1eb9ea97e7f57a40a9afa95637421e8a96b0aeafc5314af4e81` |
| `98-me/rdcuehci.sys` | 288221 | `91f1c6e75c70f7ed988dde4626da789d84fbe254f7333a30de8cd4765c82f020` |
| `98-me/rdcumsc.inf` | 3899 | `5efb81e10c6d2130ed97da94c17c3d97a6b0e15d0548635f94c88aa87aafa2de` |
| `98-me/rdcumsc.sys` | 271808 | `dbd04b25e5032963ca3e65b6953ea7b83d43f31e43c2278ae10c55f0b26cb3f9` |
| `98-me/rdcumsio.inf` | 1921 | `efc611ff4088b3cc7b1984308bc852c57a3a90a686607a901137dc8fc4bc340e` |
| `98-me/rdcumsio.pdr` | 15779 | `552d878b0bd8dedd3e91a83b502c68cbd5d62cb3e65a8ecc21ad150df2b74de1` |
| `98-me/rdcuxhci.inf` | 49617 | `cce93534f73b7027040278ed42d846e6d0053d4c9a365fadae21fa4c69b77d19` |
| `98-me/rdcuxhci.sys` | 652285 | `1c0865e9e4f7c7fdb005364f0d3c3e2d57c2c603bc27a41ed9c90807802df359` |
| `INSTALL.BAT` | 6454 | `34585fcdf923700aad5b817124bf5efe377ba14a41af01047b7497a3aa7101a5` |
| `INTEGRATE.TXT` | 11809 | `c5a90f784445b67dfafa2439e008e660cbbfc03161d5114ca5887530a5d35332` |
| `LICENSE` | 18431 | `189b1af95d661151e054cea10c91b3d754e4de4d3fecfb074c1fb29476f7167b` |
| `LICENSE-docs.md` | 2752 | `0d80b1bc69363ea26a544b8f0b0d46539b90ffbd50894b098358381ee59968a1` |
| `SETTINGS.TXT` | 39093 | `7f2a77ab99d074426258d335ac45a342ca7e284ad5bd971aa36d226cee2b6c4d` |
| `SETUP.EXE` | 78336 | `01121220192028f1bc12685d9f1a7b683f280fe85122c9f66db33a1d4eb258cc` |
| `SHA256.TXT` | 17017 | `c57796784232ef4b4fb17e86701c57cd7f09f86596c044bc6a1cd43f7f459df0` |
| `USBDRV/audio/95/rdcuau95.inf` | 1085 | `d4522d33f729a7a2abaa53f595ce9cf1dcb2d2ef4f9e1c49ed5107582cf98ff0` |
| `USBDRV/audio/95/rdcuaud.sys` | 134848 | `ebc6ce998a545e5881abf6cb80055e1bc312d1ce098f9a5e09a0078a432f7b36` |
| `USBDRV/audio/98-me/rdcuaud.inf` | 11763 | `40b6d6e731a2746eef3165818bf7f2cc5f4ee188dbb5d38b4fb0a5a0927268c9` |
| `USBDRV/audio/98-me/rdcuaud.sys` | 134848 | `00b09d2bd69e7fb28b6cefe9e874f26670f161d5eb04d1b3908498acc1355cdd` |
| `USBDRV/audio/nt-x64/rdcuaud.cat` | 2377 | `f1fa7db989a084cc64b61c5413be59842dd02749805ff9ff6fc233eab7d8052d` |
| `USBDRV/audio/nt-x64/rdcuaud.inf` | 11763 | `40b6d6e731a2746eef3165818bf7f2cc5f4ee188dbb5d38b4fb0a5a0927268c9` |
| `USBDRV/audio/nt-x64/rdcuaud.sys` | 173128 | `9d6a5c0ee26cd61d747fe96766c46c1a1ca958294c1c718963e775a9fd067200` |
| `USBDRV/audio/nt-x86/rdcuaud.inf` | 11763 | `40b6d6e731a2746eef3165818bf7f2cc5f4ee188dbb5d38b4fb0a5a0927268c9` |
| `USBDRV/audio/nt-x86/rdcuaud.sys` | 134848 | `00b09d2bd69e7fb28b6cefe9e874f26670f161d5eb04d1b3908498acc1355cdd` |
| `USBDRV/audio/nt3-4/rdcuaud.sys` | 134848 | `ebc6ce998a545e5881abf6cb80055e1bc312d1ce098f9a5e09a0078a432f7b36` |
| `USBDRV/audio/nt3-4/rdcuauwn.inf` | 1074 | `bc05b68c36ddc3f81e227a2b3e164cfcc7672c885b8130c99a1b97a42593d5ae` |
| `USBDRV/cdc/nt-x64/rdcucdc.inf` | 9625 | `7a098f762d4d0d7eaf9ac9be0a6040080adaedbba96d57a5efba3b7e5eb5b0de` |
| `USBDRV/cdc/nt-x86/rdcucdc.inf` | 9625 | `7a098f762d4d0d7eaf9ac9be0a6040080adaedbba96d57a5efba3b7e5eb5b0de` |
| `USBDRV/cdc/nt-x86/rdcucdcm.inf` | 8450 | `0dbefb316d903fca9b34cc91c30490c408ff5e59ceeb142e27cf570c86587c24` |
| `USBDRV/floppy/98-me/rdcuflp9.inf` | 1332 | `81161d8f325fd328b8d7a49921dc20915dc70af339b073f151658b0b21578b0a` |
| `USBDRV/floppy/98-me/rdcuflpm.inf` | 1240 | `2a560f662994b401197f765a12d4de0065cabbfb37038ceef59a26c3677c2312` |
| `USBDRV/hid/95/hidclass.sys` | 66496 | `93f7a2c2837c865918bf363046e2f8375015f5d2ca271561c62426a890c14220` |
| `USBDRV/hid/95/rdcuhdu.inf` | 3624 | `80b36b9209ae7de45b62e7d5be1356991e023467a1562f80679899c7aadf1694` |
| `USBDRV/hid/95/rdcuhdu.sys` | 58688 | `4248b9b63e0beda8a3eec8a27fe95cfbba4667588e69e392d9dc909e2d92c1d7` |
| `USBDRV/hid/nt3-4/hidclass.sys` | 66496 | `93f7a2c2837c865918bf363046e2f8375015f5d2ca271561c62426a890c14220` |
| `USBDRV/hid/nt3-4/rdcuhdu.inf` | 3624 | `80b36b9209ae7de45b62e7d5be1356991e023467a1562f80679899c7aadf1694` |
| `USBDRV/hid/nt3-4/rdcuhdu.sys` | 58688 | `4248b9b63e0beda8a3eec8a27fe95cfbba4667588e69e392d9dc909e2d92c1d7` |
| `USBDRV/midi/95/rdcumd95.inf` | 642 | `8e0330a82cb637af4cc62a8307ba163adae37f6a5f0678542ca5c3e5d92c91de` |
| `USBDRV/midi/95/rdcumidi.sys` | 58944 | `9877c4ba0be8cf781ee40bd055051254d467a7ec9e733dbfa18f28c784746875` |
| `USBDRV/midi/98-me/rdcumidi.inf` | 5356 | `f459e722dfd9ea0eea8d7cddbfaa0f4585629d1e5d034cab8cd4dbab07925cfc` |
| `USBDRV/midi/98-me/rdcumidi.sys` | 58944 | `8de0fd476f8ce0c60c593a7c2c6014dc22cac4de49bdaec862277a09d4c25896` |
| `USBDRV/midi/nt-x64/rdcumidi.cat` | 2381 | `69873f72005d3846b749f660df46994a345cbf6a1782bfc58644afef7f2367a2` |
| `USBDRV/midi/nt-x64/rdcumidi.inf` | 5356 | `f459e722dfd9ea0eea8d7cddbfaa0f4585629d1e5d034cab8cd4dbab07925cfc` |
| `USBDRV/midi/nt-x64/rdcumidi.sys` | 71752 | `d305811621ba70138368cbecf1dd2fdd412807dee734c44df908cde3d7142aa0` |
| `USBDRV/midi/nt-x86/rdcumidi.inf` | 5356 | `f459e722dfd9ea0eea8d7cddbfaa0f4585629d1e5d034cab8cd4dbab07925cfc` |
| `USBDRV/midi/nt-x86/rdcumidi.sys` | 58944 | `8de0fd476f8ce0c60c593a7c2c6014dc22cac4de49bdaec862277a09d4c25896` |
| `USBDRV/midi/nt3-4/rdcumdwn.inf` | 686 | `1e46a1e2d8059215d5f8bba344608e3cdec8d64344ecca40f6e766f14681c3d2` |
| `USBDRV/midi/nt3-4/rdcumidi.sys` | 58944 | `9877c4ba0be8cf781ee40bd055051254d467a7ec9e733dbfa18f28c784746875` |
| `USBDRV/network/nt-x64/rdcurnds.inf` | 2873 | `1cb37336e526a24669d3f2a2af29be898aeb5040fd4f8d1af3116563e0cf8f2c` |
| `USBDRV/network/nt-x86/rdcurnds.inf` | 2873 | `1cb37336e526a24669d3f2a2af29be898aeb5040fd4f8d1af3116563e0cf8f2c` |
| `USBDRV/printer/95/rdcuprmn.dll` | 28672 | `f8302302e8d30814ac2dc1d94396ce7ddc35a16e29a799a610b908a9ffdda2df` |
| `USBDRV/printer/95/rdcuprn.sys` | 48000 | `466288d19259e9f5f551c7f7d3ba93056b6042bd43b8b3244230905808b51863` |
| `USBDRV/printer/95/rdcuprnw.inf` | 1348 | `f835bb5e3dc5bba24baf6426f602b2af025ce0d6a24557121fd1261d5dba44f2` |
| `USBDRV/printer/98-me/rdcuprmn.dll` | 28672 | `8e23637e9269a762263ce282b55d34504b6857d68c04db9c4ad00edc77078595` |
| `USBDRV/printer/98-me/rdcuprn.inf` | 2655 | `39ecc28f9e49b7e1b42c9f585637626bdc56325180a5e43412bdaea3107d0dff` |
| `USBDRV/printer/98-me/rdcuprn.sys` | 48000 | `5c7bfe419f01eb843f5292f57015c0981b100fac2eba88a291d167d9d982da28` |
| `USBDRV/printer/98-me/rdcuprnm.inf` | 1114 | `d63509d7d114f53e46576c2cd76f42cc950160ea65a8dbe62ca643699107cd18` |
| `USBDRV/printer/nt3-4/rdcuprmn.dll` | 28672 | `f8302302e8d30814ac2dc1d94396ce7ddc35a16e29a799a610b908a9ffdda2df` |
| `USBDRV/printer/nt3-4/rdcuprn.sys` | 48000 | `466288d19259e9f5f551c7f7d3ba93056b6042bd43b8b3244230905808b51863` |
| `USBDRV/printer/nt3-4/rdcuprnw.inf` | 1348 | `f835bb5e3dc5bba24baf6426f602b2af025ce0d6a24557121fd1261d5dba44f2` |
| `USBDRV/ptp/98-me/rdcuptpm.inf` | 1965 | `9df9753bd6ec2327570384e297b02c9254e810a1146f361cfe875f02178b17a5` |
| `USBDRV/rdc-usb-function-drivers.cer` | 936 | `f1184b06ba9b03804bcb20a1df0a4519831e3a20f03524665face9be7fdd1904` |
| `USBDRV/serial/95/rdcuser.sys` | 127840 | `17190f6e2d2d97d3254f6399b72a5b02779496673aba821b661d73e80fa041de` |
| `USBDRV/serial/95/rdcuserw.inf` | 10152 | `8c6c5c556e3f56dd1ff4fdc4aae71d4c544a28758b1f9f664860e7380b276b5b` |
| `USBDRV/serial/95/rdcusrpd.vxd` | 6821 | `9fd717e2a1ddabc74a77ad1e2a3c5a0844b653acc7a5033c6d6baf6eebedfd5d` |
| `USBDRV/serial/98-me/rdcuser.sys` | 127840 | `8a90c1562f5c6f90098c75b6b928038c602065834a90554cd83ce22e6d361d6d` |
| `USBDRV/serial/98-me/rdcuser9.inf` | 15072 | `92e8d5639bf2ab48ee0e0e180918fa1be91cb5db4ed25e0f0c82c72e3bbf11ea` |
| `USBDRV/serial/98-me/rdcusrpd.vxd` | 6821 | `9fd717e2a1ddabc74a77ad1e2a3c5a0844b653acc7a5033c6d6baf6eebedfd5d` |
| `USBDRV/serial/nt-x64/rdcuser.cat` | 2703 | `385c7b8013253d7c1b873a2d7bc6ef685c88bce8d2dfb8da5e8d8f58db76c724` |
| `USBDRV/serial/nt-x64/rdcuser.sys` | 142920 | `87b9da1e57e28dbcf9746705086965ed67754780668d7781872263467e8efe8d` |
| `USBDRV/serial/nt-x64/rdcuser2.inf` | 3404 | `34b3a88edeaf2c5897ca7d246744580b534c28eed1edfa32369e454a2e18fa13` |
| `USBDRV/serial/nt-x64/rdcuserc.inf` | 1602 | `1867e345d66ac7ab876696b14d27e3a4c3bdd89d8ae4b81960b0dceadf88fd62` |
| `USBDRV/serial/nt-x86/rdcuser.sys` | 127840 | `8a90c1562f5c6f90098c75b6b928038c602065834a90554cd83ce22e6d361d6d` |
| `USBDRV/serial/nt-x86/rdcuser2.inf` | 3404 | `34b3a88edeaf2c5897ca7d246744580b534c28eed1edfa32369e454a2e18fa13` |
| `USBDRV/serial/nt-x86/rdcuserc.inf` | 1602 | `1867e345d66ac7ab876696b14d27e3a4c3bdd89d8ae4b81960b0dceadf88fd62` |
| `USBDRV/serial/nt3-4/rdcuser.sys` | 127840 | `17190f6e2d2d97d3254f6399b72a5b02779496673aba821b661d73e80fa041de` |
| `USBDRV/serial/nt3-4/rdcuserw.inf` | 10200 | `460c96bd071860d3f2089bbecbd70e91c99b49e47219c729cf5efb72fb427dd5` |
| `USBDRV/storage/98-me/rdcumsc.sys` | 271808 | `dbd04b25e5032963ca3e65b6953ea7b83d43f31e43c2278ae10c55f0b26cb3f9` |
| `USBDRV/storage/98-me/rdcurtsm.inf` | 2692 | `c8c1d4dededb5e17d055474eb93f13a5a98fce0337f6df5b558f699699aece27` |
| `USBDRV/test/uac1/98-me/README.TXT` | 1330 | `7a6ee9402a5f10010a28c92a88599a5fd7bb9ec3bf2fbb9151b38134553f006c` |
| `USBDRV/test/uac1/98-me/rdcuuac1.inf` | 4085 | `c88058979f94570fc25bf4769dac7b60c31319f1e37167b4b92bc2be1c727c81` |
| `USBDRV/test/uac1/98-me/rdcuuac1.sys` | 68928 | `080bb6813ceaeecc0c9de4f6d39a4541c4247652db713f94f2690c2f37568ac6` |
| `USBDRV/video/98-me/rdcucam.exe` | 28672 | `b4a7afdd240771251570e40403bb332ec473ed80d68da8caa1bb9defb86bfbd1` |
| `USBDRV/video/98-me/rdcuvdu.inf` | 4464 | `1ed4254399ea68d657c4c27767d87cf2f882d187111bb8f1a8597b3835e592c6` |
| `USBDRV/video/98-me/rdcuvdu.sys` | 66016 | `90cb82ce013b4d1d093171b615f75e8aadf57b95393966f4bad597a0b9b985d0` |
| `USBDRV/video/nt-x86/rdcucam.exe` | 28672 | `b4a7afdd240771251570e40403bb332ec473ed80d68da8caa1bb9defb86bfbd1` |
| `USBDRV/video/nt-x86/rdcuvdu.inf` | 4464 | `1ed4254399ea68d657c4c27767d87cf2f882d187111bb8f1a8597b3835e592c6` |
| `USBDRV/video/nt-x86/rdcuvdu.sys` | 66016 | `90cb82ce013b4d1d093171b615f75e8aadf57b95393966f4bad597a0b9b985d0` |
| `nt-x64/cm/rdcucm.cat` | 2358 | `c2efb55b4258cb34a2d9e4c15e5f6550ccaf3286817680425ae9d80e82719d9e` |
| `nt-x64/cm/rdcucm.inf` | 13286 | `315a868877d14e81c48ffe52370b1b32be6096991fe064e2b4b65009ada25e78` |
| `nt-x64/cm/rdcucm.sys` | 729144 | `73a635467162104adae5263c0cc35249e7680389541157f9a02539f2bf821979` |
| `nt-x64/cm/rdcucmf.cat` | 2360 | `9e2da5480151cc5f2b6532dc63e124971176d374f7cec04bb8d7a9348c88902f` |
| `nt-x64/cm/rdcucmf.inx` | 10499 | `425ff097411b8598adb9e1b4de29e47a0471337384157ef42ade3f39cae6becd` |
| `nt-x64/cm/tbnet/rdcunet.cat` | 2694 | `a7ab6be7572f74043c926d0222dfb813332619f35129342601f61a7d6d4c28fe` |
| `nt-x64/cm/tbnet/rdcunet.inf` | 3679 | `30606eb740e3ab5e133ddc25eae53e34f7a6485d46f75cefa8224651ff434cd5` |
| `nt-x64/cm/tbnet/rdcunet.sys` | 25144 | `5ea776eb0048f89023a07bfd5531f5dfd29edc2dc727b92d356ef7e6b7c4a8c7` |
| `nt-x64/cm/tbnet/rdcunet6.sys` | 25144 | `cd6c5358ab752bf2d95b5a5e29516ce1d33b8619f13bef74bf4359dbfbb665c5` |
| `nt-x64/rdcuas.cat` | 2373 | `f6e3b7bbd633d1bf6d734a334c8f4d2062e02bcae792ed440f48ed7c260073c1` |
| `nt-x64/rdcuas.inf` | 5968 | `dc57f9558d78b5324d67a672dda16640fec595de49755f8c0dc990bcfc4a8e09` |
| `nt-x64/rdcuas.sys` | 144968 | `477d40e3d8d30fc2ab04b14e101a89bc957660fe5df2974e4c0dbf7b34770566` |
| `nt-x64/rdcuflpn.inf` | 1291 | `4ab4cc33871c5192d9bc4cf096cd139be474f451499d6768f48538c04eeb1a9a` |
| `nt-x64/rdcutest.cer` | 926 | `c7b3709529cb8defea354bed49969bb1df6928ad1e128662eb40e70c262b0fff` |
| `nt-x64/rdcuxhci.cat` | 2366 | `6c85715b823d4689b28f391084ba948a2292fafd56bd295d59376ced500bcbc4` |
| `nt-x64/rdcuxhci.inf` | 12698 | `7a77a0075910158f0e3ba8a34cface5f6025a9ca8a2074e17d191ccfd13f31a5` |
| `nt-x64/rdcuxhci.sys` | 736312 | `991b0421e400e1ad876ea94860b03def695914af0ff005bc7675c6294d75b0f4` |
| `nt-x64/txtsetup.oem` | 2646 | `1b222a7e42a6a9a5c25e9b7b293b66701c14f06957a32de4c76333bac1bac8d0` |
| `nt-x86/cm/RDCUPFW.SYS` | 13724 | `68389a14734504b1a08a608ae8a077c8e26d6474a12eb783c4980df44899bf1d` |
| `nt-x86/cm/rdcucm.inf` | 17593 | `348ca73aeb40bcdbee8902ff3fb604f529bbf13e23a4c9587d2b085b8cf83926` |
| `nt-x86/cm/rdcucm.sys` | 709867 | `7474304bb8c6c2f03d4a0d812421dd58ffa810275a7dca01543f02e6fc5a445f` |
| `nt-x86/cm/rdcucmf.inx` | 11569 | `d1fe220d5cd39e3a905eddfb094a2ebc2cc30f852ece2e297cf3f3849a7f682e` |
| `nt-x86/cm/rdcuhlpr.sys` | 6912 | `3371051ea38894d689039f4c6ec6e44b1bb8f48dfd8557c969c1c6fc3bb7c179` |
| `nt-x86/cm/tbnet/rdcunet.inf` | 5624 | `9edf2e1704d562a21c05b77de7d0eb34fcca4b86a240cb9226ba310a5b16f128` |
| `nt-x86/cm/tbnet/rdcunet.sys` | 24268 | `b095413c6e5b1b267c638fbd4a4e0f8d9e010b088393d5d274c2fd00350cd846` |
| `nt-x86/cm/tbnet/rdcunet6.sys` | 18432 | `d8751aef2e4e181fc1b78eac37465267eb0de4aac39e5f49717b151237007ccc` |
| `nt-x86/rdcuas.inf` | 5968 | `dc57f9558d78b5324d67a672dda16640fec595de49755f8c0dc990bcfc4a8e09` |
| `nt-x86/rdcuas.sys` | 204608 | `79463d9e86231e0c9878917d02aa17730c15abc7f6e21e5c66628a437dcd4be4` |
| `nt-x86/rdcuehci.inf` | 7571 | `3df2b1c67f6ab1eb9ea97e7f57a40a9afa95637421e8a96b0aeafc5314af4e81` |
| `nt-x86/rdcuehci.sys` | 288221 | `91f1c6e75c70f7ed988dde4626da789d84fbe254f7333a30de8cd4765c82f020` |
| `nt-x86/rdcuflpn.inf` | 1291 | `4ab4cc33871c5192d9bc4cf096cd139be474f451499d6768f48538c04eeb1a9a` |
| `nt-x86/rdcuhlpr.sys` | 6912 | `3371051ea38894d689039f4c6ec6e44b1bb8f48dfd8557c969c1c6fc3bb7c179` |
| `nt-x86/rdcuxhci.inf` | 49617 | `cce93534f73b7027040278ed42d846e6d0053d4c9a365fadae21fa4c69b77d19` |
| `nt-x86/rdcuxhci.sys` | 652285 | `1c0865e9e4f7c7fdb005364f0d3c3e2d57c2c603bc27a41ed9c90807802df359` |
| `nt-x86/txtsetup.oem` | 7275 | `1a67558cb5bd44270f57dfbe8ab084340251e6e94d19346bc276000757eea410` |
| `nt3-4/cm/rdcucm.sys` | 709867 | `7474304bb8c6c2f03d4a0d812421dd58ffa810275a7dca01543f02e6fc5a445f` |
| `nt3-4/cm/rdcucmf.inx` | 11569 | `d1fe220d5cd39e3a905eddfb094a2ebc2cc30f852ece2e297cf3f3849a7f682e` |
| `nt3-4/cm/rdcucmw.inf` | 9812 | `81690720086aa7f0ed75e9e449f8dfaf1233fad0753256313b7c8e646a1ed6a0` |
| `nt3-4/cm/tbnet/nt31/oemsetup.inf` | 15025 | `3f16dc43e83e979167933b2c9a43cf4d65949fb220a44e993b6d27350bb479b9` |
| `nt3-4/cm/tbnet/nt31/rdcun31.sys` | 21100 | `b3870255f9bb0d38e7a99a965331179b07876fc9edac24e021aa9cb6ab61e446` |
| `nt3-4/cm/tbnet/oemsetup.inf` | 12957 | `1682c5a68c0a65c1de49901ea85af0586dc2eafc21264fd10c07b9c1ac8c4230` |
| `nt3-4/cm/tbnet/rdcunet.sys` | 18944 | `527ff20e0d548ee39cd7cc163fced3debf9a3e44d4722f938a4a3c4a355d79c6` |
| `nt3-4/rdcuehci.sys` | 288221 | `91f1c6e75c70f7ed988dde4626da789d84fbe254f7333a30de8cd4765c82f020` |
| `nt3-4/rdcuehcw.inf` | 7709 | `d223e137ba08a963a5e0ef1c9b3b0d77c5267d2d6ef2023bdbcf1d260a9b6a62` |
| `nt3-4/rdcumsc.sys` | 271808 | `17adda086ad8f388ca94370565616bfb4334bd43209fbc636c8a0264f1299728` |
| `nt3-4/rdcumscw.inf` | 4744 | `7991e260649953aa4d3d82683114438c8dcb6ba5ed651d0ad324934ba91685d4` |
| `nt3-4/rdcuusbd.sys` | 7168 | `3005e2f7b5d5fd18164e2b84d72285dde2ab0353ceb8bef1d683e0aadd2a2a86` |
| `nt3-4/rdcuxhci.sys` | 652285 | `1c0865e9e4f7c7fdb005364f0d3c3e2d57c2c603bc27a41ed9c90807802df359` |
| `nt3-4/rdcuxhcw.inf` | 26924 | `c7463072c8e8dcd8a2f75aab2bdbd41dcf423b7d97a9a2d1a01870d1f204599e` |
| `readme.txt` | 34680 | `749e91f599cf4171589693225a8e837f49f032befafafa3821edb78fc9efad44` |
| `tools/rdcuinst/RDCUDI.EXE` | 20174 | `40a37dc647e1286c2ccc8fe57ac9ec0e934d44ead755f70f33ad39553dd82cce` |
| `tools/rdcuinst/RDCUFIN.EXE` | 741376 | `b1f626d8085ed6133ec756573cb9ee4c41132d80ef010de4ff5801501d03b7ce` |
| `tools/rdcuinst/RDCUFN64.EXE` | 1128448 | `a5ef239e297fd7cc6199422f6b4e5a846776dd58acc27b9090df7d571654fb4e` |
| `tools/rdcuinst/RDCUIN64.EXE` | 1896960 | `43bdfb2ab9a2c8e9eb73733f48e627348f02c672a0c8e59d76111d1d4d655758` |
| `tools/rdcuinst/RDCUINST.EXE` | 1206784 | `d4c2967d615f0cadaf7391ec45b5a3ce499385693365aa3311597f23340d3fb9` |
| `tools/rdcuinst/RDCUSC64.EXE` | 1865728 | `206e9c68f671fb307a7b8499bae5ac9feefbe3d393b32bc74a0adf9d9e2207ab` |
| `tools/rdcuinst/RDCUSCR.EXE` | 1185280 | `133e9a7ca6c8281aa84d7378efb21291a1f5da9a2c7e949b6efd685c22fb5fed` |
| `tools/rdcuinst/RDCUWIZ.EXE` | 1331200 | `ca0530433a9e836aebd21bb9e490b1c451bf5d9baaf8d8c286af3578f2a59836` |
| `tools/rdcuinst/RDCUWZ31.EXE` | 1332736 | `3cced1abb73c723ceea67f772d4b3b4d3ca24be2d57dba94cefb79253c6abadf` |
| `tools/rdcuinst/RDCUWZ64.EXE` | 2042368 | `2669dc68bb65fc03cbda8e898e6b363d7d87fa2dd4df59ea3bbd9e38b117010a` |
| `tools/rdcuinst/README.TXT` | 50844 | `fed568b06510d487ccddca1184f4a02fd5635f8fbd8bc69700bee17ad99b3042` |
| `tools/rdcumark/RDCUMARK.EXE` | 188416 | `837411ff986848a574e2e5feb2adbbf46cc06a873cd22b091907dab38bbadc5c` |
| `tools/rdcumark/RDCUMK64.EXE` | 221696 | `1b6c244a99660ddaddb5ac3ab316376b6605d6882a06e9946966f3cbd4b7c4ad` |
| `tools/rdcumark/README.TXT` | 4609 | `88af6632957108941890b8e4fb89ed287a105f9d45aae0fc85e85c63bcb7ddc9` |
| `tools/rdcuqual/QUALREP.BAT` | 3017 | `8494302d3c1076805ea84cdc2302e50826c3627eebdeb9c21753a8da2133bf32` |
| `tools/rdcuqual/RDCUQUAL.EXE` | 178494 | `20618370d35b3ca3bc5353a68bfb46638e355070e1842e29e4414be6f683d0d4` |
| `tools/rdcuqual/RDCUQUAL.TXT` | 41112 | `f49ac0a22994797068b9c54aedfcc251393f74ecc0416aa52b5b6da08ca150c7` |
| `tools/rdcutree/RDCUTR31.EXE` | 854016 | `d44cbd3dff0009c56bbf7e037c598149a0065915c3d1085d75f29a52b64231ce` |
| `tools/rdcutree/RDCUTR32.EXE` | 864256 | `56caaaf5a5d0dd4e4b9094f16807cd61a4cea746c072064e8c9c15bfae79d266` |
| `tools/rdcutree/RDCUTR64.EXE` | 1169920 | `777ac11791d4053cccc591454ad961a43f2f1b9eebd84f98fbb6b6732e9f14e2` |
| `tools/rdcutree/README.TXT` | 39503 | `cf59e77a89fe3aed99d4c775f215f548e35fdef185504333eaccbe80e99a01e0` |
