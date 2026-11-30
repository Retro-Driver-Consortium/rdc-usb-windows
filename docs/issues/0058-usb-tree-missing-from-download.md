# 0058 - RDC USB Tree missing from the Windows download

A user reported that a Windows release 1 download omitted RDC USB Tree. The report concerns the download contents for Windows 98 SE, ME and the supported NT systems, including x64. It did not identify a particular device or controller.

The Tree build produces both images. Setup checks for the image for its own architecture under the extracted package's `tools\rdcutree\`. The packaging script had no copy step for that folder, so Setup could neither install the Tree nor offer its Start at login choice from the affected download.

The packaging fix stages both images and the Tree's readme at the path already specified in [design record 0002](../design/0002-installer-and-tree-adaptation.md). The download inventory checks require the set for new builds.
