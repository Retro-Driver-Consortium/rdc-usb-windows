# releases

Before cutting a release, follow [the release gates checklist](../docs/build-and-test.md#the-release-gates).
Each release's section below links its install legs record: the release download installed in emulator guests before upload (archive, guest Windows version and architecture, install path and result), written by the cut as `docs/testing/release-install-<version>.md`.

USB boot, including Windows Setup driver media and installed-system conversion, is planned for release 2 (roadmap question 2036).

0.1.2.0 drafts for the first public download
([release notes](../docs/using/release-notes-0.1.2.0.md) and
[download readme](../docs/using/readme-0.1.2.0.txt)).

From 0.1.2.0 each release has one download, `rdc-usb-windows-<version>.zip`
(maintainers). It carries no `EXTDRV\` and the external pin is no longer part
of a release.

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
