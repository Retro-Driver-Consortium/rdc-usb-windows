"""The install media the gap analysis reads, and what is taken from each.

Each image is named by its file name and SHA-256.  extract.py finds the
file by name anywhere under the media folder given to it and refuses an
image whose hash differs.
"""

# kind 'nt': members are paths inside the image (7-Zip wildcards).  A
# member whose name ends in '_' is a compressed file (SZDD on NT 3.1, a
# one-file CAB later) and is expanded.  Some systems also take members
# out of a CAB inside the image ('cab_members').
#
# kind '9x': the setup folder's CAB set is extracted, then every file of
# the listed extensions inside it.
#
# kind 'supp': a supplement read on top of the CAB set of its 'base'.

SYSTEMS = [
    {
        'id': 'nt31',
        'label': 'NT 3.1',
        'image': 'winnt31-wks-3.10.511.1.iso',
        'names': ['Disk01.iso'],
        'size': 158769152,
        'sha256': 'ee2a27153c0942b6b82f9b15145f3b7eaa34b331add1d077cc6f8d69b9223c0b',
        'kind': 'nt',
        'members': ['I386\\NTOSKRNL.EX?', 'I386\\NTKRNLMP.EX?',
                    'I386\\HAL*.DL?', 'I386\\NDIS.SY?', 'I386\\SCSIPORT.SY?',
                    'I386\\USBD.SY?'],
    },
    {
        'id': 'nt35',
        'label': 'NT 3.5',
        'image': 'winnt35-wks-3.50.807.iso',
        'names': ['Microsoft Windows NT 3.5 Workstation (3.50.807).iso'],
        'size': 258607104,
        'sha256': '109d2c28e3d774e01987434b11c622fbf336e01f28eec2eafe40544f166852d1',
        'kind': 'nt',
        'members': ['I386\\NTOSKRNL.EX?', 'I386\\NTKRNLMP.EX?',
                    'I386\\HAL*.DL?', 'I386\\NDIS.SY?', 'I386\\SCSIPORT.SY?',
                    'I386\\USBD.SY?'],
    },
    {
        'id': 'nt351',
        'label': 'NT 3.51',
        'image': 'winnt351-wks-3.51.1057.1-en.iso',
        'names': ['en_winnt_3.51.wks.iso'],
        'size': 272793600,
        'sha256': 'b9d0e8417c1f502d1de22c249401b593be2a7fe59524b27a624dfa8dedaa099c',
        'kind': 'nt',
        'members': ['I386\\NTOSKRNL.EX?', 'I386\\NTKRNLMP.EX?',
                    'I386\\HAL*.DL?', 'I386\\NDIS.SY?', 'I386\\SCSIPORT.SY?',
                    'I386\\USBD.SY?'],
    },
    {
        'id': 'nt40',
        'label': 'NT 4.0',
        'image': 'winnt40-wks-4.00.1381-sp1-en.iso',
        'names': ['winnt40wks_sp1_en.iso'],
        'size': 605820928,
        'sha256': '4b397a3d60cab870d0b27c4fe2fe1f2942343cda5494733dfd268ae0d3695f42',
        'kind': 'nt',
        'members': ['I386\\NTOSKRNL.EX?', 'I386\\NTKRNLMP.EX?',
                    'I386\\HAL*.DL?', 'I386\\NDIS.SY?', 'I386\\SCSIPORT.SY?',
                    'I386\\USBD.SY?'],
    },
    {
        'id': 'w95rtm',
        'label': '95 RTM',
        'image': 'win95-rtm-oem.iso',
        'names': ['Microsoft Windows 95 (OEM) (RTM).iso'],
        'size': 631203840,
        'sha256': '4cf4dc217b52338482d4a50997ac107abe63156bfe00bc65998124d265bcbace',
        'kind': '9x',
        'setup_dir': 'win95',
    },
    {
        'id': 'w95',
        'label': '95 OSR2',
        'image': 'win95-osr2-4.00.1111.iso',
        'names': ['windows95b.iso'],
        'size': 626272256,
        'sha256': 'b4f39760e99b1f53d8de40bc1485463b91684a17265d89366fc5227cc1d99900',
        'kind': '9x',
        'setup_dir': 'win95',
    },
    {
        # The OSR 2.1 USB supplement, read on top of the OSR2 CAB set: its
        # files take the place of the same-named files of that set and of
        # the same-named modules in its VMM32.VXD (its DETROIT.INF copies
        # its VxDs to the VMM32 folder, LDID 22).
        'id': 'w95supp',
        'label': '95 + USB supplement',
        'image': 'win95-osr2.1-usbsupp.exe',
        'names': ['USBSUPP.EXE', 'usbsupp.exe'],
        'size': 964960,
        'sha256': '5da31d0b26a0fb73cacaaa14a3cef0e828b3110b1c67f7a447081c0237370e8d',
        'kind': 'supp',
        'base': 'w95',
        'inner': 'WDMUSB.EXE',
    },
    {
        'id': 'w95osr25',
        'label': '95 OSR2.5',
        'image': 'win95-osr2.5-4.03.1216-en.iso',
        'names': ['Win95_OSR25.iso'],
        'size': 618229760,
        'sha256': '493212b2a3cd391269e55a8fde5ee0a35e29ddece4b5910ec49df69ab62f5e26',
        'kind': '9x',
        'setup_dir': 'win95',
    },
    {
        'id': 'w98fe',
        'label': '98 FE',
        'image': 'win98fe-retail.iso',
        'names': ['Windows 98 FE (101 - Retail Full).iso'],
        'size': 651444224,
        'sha256': 'd8cc13d94cc749bb2ea55df9e612c4fa989cc132b9873293f498760c8ddbc69b',
        'kind': '9x',
        'setup_dir': 'win98',
    },
    {
        'id': 'w98se',
        'label': '98 SE',
        'image': 'win98se-4.10.2222.iso',
        'names': ['Win98SE.iso'],
        'size': 656203776,
        'sha256': 'c048c31e414e3fe4fec1cdbba42c62452f7df5e9f3afd62464823de4def7f584',
        'kind': '9x',
        'setup_dir': 'win98',
    },
    {
        'id': 'wme',
        'label': 'ME',
        'image': 'winme-4.90.3000-oem.iso',
        'names': ['Windows Me OEM Full.iso'],
        'size': 522991616,
        'sha256': 'aa7b36e0249e3fe4f100a976a98d2e06f94635cbd6b247610001a4f37ccb67c4',
        'kind': '9x',
        'setup_dir': 'win9x',
    },
    {
        'id': 'w2k',
        'label': '2000',
        'image': 'win2k-pro-5.00.2195.1-retail-en.iso',
        'names': ['5.00.2195.1_x86fre_Professional_en-us-W2PFPP_EN.iso'],
        'size': 378122240,
        'sha256': '0d901b135b29826e34588e3a9facd33dbed299be38a773fe36c75a13ea2740c1',
        'kind': 'nt',
        'members': ['I386\\NTOSKRNL.EX?', 'I386\\NTKRNLMP.EX?',
                    'I386\\HAL*.DL?', 'I386\\NDIS.SY?', 'I386\\SCSIPORT.SY?',
                    'I386\\USBD.SY?'],
    },
    {
        'id': 'w2ksp4',
        'label': '2000 SP4',
        'image': 'win2k-pro-sp4.iso',
        'names': ['win2ksp4.ISO'],
        'size': 386859008,
        'sha256': 'e3816f6e80b66ff686ead03eeafffe9daf020a5e4717b8bd4736b7c51733ba22',
        'kind': 'nt',
        'members': ['I386\\NTOSKRNL.EX?', 'I386\\NTKRNLMP.EX?',
                    'I386\\HAL*.DL?', 'I386\\NDIS.SY?', 'I386\\SCSIPORT.SY?',
                    'I386\\USBD.SY?'],
    },
    {
        'id': 'xpsp3',
        'label': 'XP SP3',
        'image': 'Win XP Pro SP3 OEM original.iso',
        'size': 621314048,
        'sha256': '47e08ec0d987783411efe47dc3582824e4abd5b0931059d34c2f644bb4144f98',
        'kind': 'nt',
        'members': ['I386\\NTOSKRNL.EX?', 'I386\\NTKRNLMP.EX?',
                    'I386\\HAL*.DL?', 'I386\\NDIS.SY?', 'I386\\SCSIPORT.SY?',
                    'I386\\USBD.SY?'],
    },
]

# Columns of the call table, in order.
COLUMNS = [
    ('nt31', 'NT 3.1'), ('nt35', 'NT 3.5'), ('nt351', 'NT 3.51'),
    ('nt40', 'NT 4.0 SP1'), ('w95rtm', '95 RTM'), ('w95', '95 OSR2'),
    ('w95supp', '95 + USB supplement'), ('w95osr25', '95 OSR2.5'),
    ('w98fe', '98 FE'), ('w98se', '98 SE'), ('wme', 'ME'),
    ('w2k', '2000'), ('w2ksp4', '2000 SP4'), ('xpsp3', 'XP SP3'),
]

# The Windows 2000 images ehci.py reads for their EHCI files.
W2K_EHCI = [
    {'id': 'w2k', 'label': '2000, first release',
     'image': 'win2k-pro-5.00.2195.1-retail-en.iso',
     'names': ['5.00.2195.1_x86fre_Professional_en-us-W2PFPP_EN.iso'],
     'size': 378122240,
     'sha256': '0d901b135b29826e34588e3a9facd33dbed299be38a773fe36c75a13ea2740c1'},
    {'id': 'w2ksp1', 'label': '2000 with SP1 integrated',
     'image': 'win2k-pro-sp1-5.00.2195.1620-oem-en.iso',
     'names': ['5.00.2195.1620_x86fre_client-professional_oem_en-us-SP1POEM_EN.iso'],
     'size': 395317248,
     'sha256': 'eb949ee8f03eb23c311a80e59792cba79c2944d1f74fde4dec2c56f7f5fc20ba'},
    {'id': 'w2ksp3', 'label': '2000 with SP3 integrated',
     'image': 'win2k-pro-sp3-oem.iso',
     'names': ['Windows2000ProfessionalSP3.iso'],
     'size': 390254592,
     'sha256': 'f6d880e6447933d224061897503055f5a6345ca3507f3b9f4c7ba2f6aa6fc2a5'},
    {'id': 'w2ksp4', 'label': '2000 with SP4 integrated',
     'image': 'win2k-pro-sp4.iso',
     'names': ['win2ksp4.ISO'],
     'size': 386859008,
     'sha256': 'e3816f6e80b66ff686ead03eeafffe9daf020a5e4717b8bd4736b7c51733ba22'},
]

# The further NT images frameworkexports.py reads beside those of SYSTEMS
# (task 14.1): Windows 2000 with Service Pack 1 and 3 integrated (the
# images of W2K_EHCI) and Windows XP's first release.
FRAMEWORK_EXTRA = [
    {'id': 'w2ksp1', 'label': '2000 SP1', 'kind': 'nt',
     'image': W2K_EHCI[1]['image'], 'names': W2K_EHCI[1]['names'],
     'size': W2K_EHCI[1]['size'], 'sha256': W2K_EHCI[1]['sha256']},
    {'id': 'w2ksp3', 'label': '2000 SP3', 'kind': 'nt',
     'image': W2K_EHCI[2]['image'], 'names': W2K_EHCI[2]['names'],
     'size': W2K_EHCI[2]['size'], 'sha256': W2K_EHCI[2]['sha256']},
    {'id': 'xprtm', 'label': 'XP', 'kind': 'nt',
     'image': 'EN_Microsoft_Windows_XP_PRO_RTM_CD_VL.iso',
     'size': 512342016,
     'sha256': '63763b1e0d3a15b1604ad5fca725d2c53cfecc766ee8272019adcf45663cf863'},
]

# The xHCI98 3.6.0.0 snapshot, as tracked in that
# repository under releases/3.6.0.0.  The 32-bit PE binaries; 98-me holds
# the same xhci98.sys, xhciuas.sys, xhcicm.sys and xhcinet.sys as nt-x86
# (same SHA-256), and XHCIPFW.VXD, an LE VxD with no PE imports.
XHCI98_RELEASE = 'releases/3.6.0.0'
XHCI98_BINARIES = [
    # (path under the release, role, loads on Windows 98 SE and ME)
    ('nt-x86/xhci98.sys', 'bus driver', True),
    ('nt-x86/xhciuas.sys', 'UAS driver', True),
    ('nt-x86/cm/xhcicm.sys', 'Thunderbolt 3 / USB4 connection manager', True),
    ('nt-x86/cm/tbnet/xhcinet.sys', 'network miniport, NDIS 5', True),
    ('nt-x86/cm/tbnet/xhcinet6.sys', 'network miniport, NDIS 6.20', False),
    ('nt-x86/xhcihlpr.sys', 'helper', False),
    ('nt-x86/cm/XHCIPFW.SYS', 'XHCIPFW, NT build', False),
]
XHCI98_98ME_SAME = ['98-me/xhci98.sys', '98-me/xhciuas.sys',
                    '98-me/cm/xhcicm.sys', '98-me/cm/tbnet/xhcinet.sys']
XHCI98_NOT_PE = ['98-me/cm/XHCIPFW.VXD']

# Real NDIS 5.0 miniports with a WDM lower edge that load on Windows 98,
# whose imports are set against the tables (task 14.4).  Paths under the
# xHCI98 input folder: a release binary and an optional vendor driver package
# under tools.
NDIS_SAMPLES = [
    ('releases/3.6.0.0/98-me/cm/tbnet/xhcinet.sys',
     "xHCI98's network miniport"),
    ('tools/AX88772_772A_WinME98SE_v3.0.3.12/AX88772.SYS',
     'ASIX AX88772 USB Ethernet driver for 98 SE and ME'),
]

# Driver kits whose headers give the structure layouts (layout.py).  The
# Windows 2000 DDK is read from an installed copy (--w2kddk) and the
# Windows 98 SE DDK from its installer (--w98ddk), each checked by the
# SHA-256 of each header.
KITS = [
    {
        'id': 'nt31ddk',
        'label': 'NT 3.1 DDK',
        'image': 'winnt31-sdk-ddk-msdn.iso',
        'names': ['winnt31-sdk-ddk-msdn-oct1994.iso', 'NT3.1_DDK+SDK.ISO'],
        'size': 642015232,
        'sha256': 'f9ffdd7854302d44170be17b8bf7b185fa9d3327a44225dbdab981b282a50849',
        'members': ['DDK\\INC\\NTDDK.H', 'DDK\\INC\\NTDEF.H'],
        'headers': ['NTDDK.H', 'NTDEF.H'],
    },
    {
        'id': 'nt351ddk',
        'label': 'NT 3.51 DDK',
        'image': 'winnt351-ddk-3.51.1057.1.iso',
        'names': ['winnt_ddk.iso'],
        'size': 290973696,
        'sha256': 'e7d1e90526cc431ab2dddbf8f211a2c9a2d7f9c1900d74e46cf842ed9981b530',
        'members': ['DDK\\INC\\NTDDK.H', 'DDK\\INC\\NTDEF.H'],
        'headers': ['NTDDK.H', 'NTDEF.H'],
    },
    {
        'id': 'nt40ddk',
        'label': 'NT 4.0 DDK',
        'image': 'winnt40-ddk-4.00.1381.iso',
        'names': ['winnt40.ddk.iso'],
        'size': 164300800,
        'sha256': '1a4cf124c834c0138da13e19b98838abe50f59079219d6c55f9371cdd2d7ee17',
        'members': ['ddk\\inc\\NTDDK.H', 'ddk\\inc\\NTDEF.H'],
        'headers': ['NTDDK.H', 'NTDEF.H'],
    },
    {
        # The WDM header for Windows 95 USB in the NT 4.0 DDK image; it
        # includes ntdef.h, taken from the same kit's ddk\\inc.
        'id': 'nt40ddk-w95usb',
        'label': 'NT 4.0 DDK, win9x\\usb\\ntddk\\inc\\wdm.h',
        'image': 'winnt40-ddk-4.00.1381.iso',
        'names': ['winnt40.ddk.iso'],
        'size': 164300800,
        'sha256': '1a4cf124c834c0138da13e19b98838abe50f59079219d6c55f9371cdd2d7ee17',
        'members': ['win9x\\usb\\ntddk\\inc\\wdm.h',
                    'win9x\\usb\\ntddk\\inc\\ntpoapi.h', 'ddk\\inc\\NTDEF.H'],
        'headers': ['wdm.h', 'ntpoapi.h', 'NTDEF.H'],
    },
    {
        # The Windows 98 SE DDK, read from its installer win98se_ddk.exe as
        # an archive (--w98ddk names the folder that holds it): the CAB of
        # its headers, whose members are the inc/win98 files named flat.
        'id': 'w98seddk',
        'label': 'Windows 98 SE DDK',
        'installed': 'w98ddk',
        'installer': 'win98se_ddk.exe',
        'sha256': '08318354cbac0b17d2e976a70b901ceb336947e76e4af8c869efdc6327a6a5dc',
        'cab': 'INCS_DDK.CAB',
        'cab_members': [('INC_WIN98_WDM.H', 'wdm.h'),
                        ('INC_WIN98_NTDEF.H', 'ntdef.h'),
                        ('INC_WIN98_NTPOAPI.H', 'ntpoapi.h')],
        'headers': ['wdm.h', 'ntdef.h'],
        'sha256_files': {
            'wdm.h': 'f6f768f802190b32066cb55acd1483aadcc498e5c7d9f2f03fc932f1bae28703',
            'ntdef.h': 'c6bd8bacc870f741d0bdf1390dad10a49e1f84f0332551c4fe9d3e2b38ae0a29',
        },
    },
    {
        'id': 'w2kddk',
        'label': 'Windows 2000 DDK',
        'installed': 'w2kddk',
        'members': ['inc\\wdm.h', 'inc\\ntdef.h'],
        'headers': ['wdm.h', 'ntdef.h'],
        'sha256_files': {
            'wdm.h': 'abd023148d741609f266f7f15f8fdb855ac54c9a17b62e9cda8a893d9f739e85',
            'ntdef.h': '132ce29f4250bc1f3e02b985ea9e0032a84753d004f247f33d6fcee2afbcac60',
        },
    },
]
