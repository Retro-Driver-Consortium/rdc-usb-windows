# releases

USB boot, including Windows Setup driver media and installed-system conversion, is planned for release 2 (roadmap question 2036).

What each published release contained.

- [Release 1 (0.1.1.0)](../docs/using/release-notes.md)

## Release 1 (0.1.1.0)

[releases/0.1.1.0/](0.1.1.0/) holds the exact files from the base download.
Release 1 downloads are `rdc-usb-windows-0.1.1.0.zip` and
`rdc-usb-windows-0.1.1.0-external.zip`.

- Release source (rdc-usb-windows) is commit `bcf186819e0f0d60af30f43652afe29c819ab432`.
- rdc-usb-core is pinned at `b8bbfc854c0ca4846b89f2031653e28890db01fa`.
- rdc-usb-function-drivers 0.1.1.0 is pinned at `ed39bc441930a9c79db48326c42ab758d42fb8ec`.
- rdc-usb-external-drivers is pinned at `18838de2e83b8f166c2e2b81d14a9bb0a074dd47`.

| Published download | Bytes | SHA-256 |
|---|---:|---|
| `rdc-usb-windows-0.1.1.0.zip` | 8934929 | `84515c538765964d01635c17a022ae060566377d83da9cc7a3f143eb735b606f` |
| `rdc-usb-windows-0.1.1.0-external.zip` | 212622388 | `7ed0e99b65a5226537ed4efab68f4ecd2f41abd9f45929d938a70ba7a9e973b0` |

The optional `-external` download holds the base payload plus `EXTDRV\`,
with its own `SHA256.TXT` for the full payload. `EXTDRV\` holds drivers by
other makers, with their notices in `EXTDRV\NOTICE.md`, and ships only in
that download. When `EXTDRV\` is present, Setup shows the External drivers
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
