# 0199. Recognize the Windows 98 SE shakedown shell

Status: agreed under the maintainers' blanket decision.

The round 9 initial installer wait rejected the blue Windows 98
wallpaper desktop. Its archived full frame has SHA-256
483d0b724a4bcb0d443f4dfe89d36e30ab709c8a54322293ba76de398094ddac.
Round 8 shows teal wallpaper with the same taskbar structure and pointer
position. The archives do not establish why the wallpaper differed.

For the 640x480 98 SE shakedown profile, recognize the bottom taskbar's
highlight and face, raised Start button, and Quick Launch separator and
icon strip by geometry and color ranges with allowance for pointer
occlusion. Exclude the clock and desktop shortcut pixels from the
positive test. Require an idle task strip and reject an active title bar
or broad neutral window surfaces in the workspace. The latter check
also covers inactive and untitled classic windows. Both archived
wallpapers have short neutral spans from icons and text. Keep the
five-second desktop settle and the foreground and command verification
before sending keys.

During 98 SE readiness, track consecutively observed unknown frames.
Use dimensions and pixels for stability and omit changing tray contents
when the taskbar is visible. A recognized desktop, known wizard page
or changed signature resets the unknown interval. At 120 seconds, save
the observed frame with its foreground evidence and fail as RIG in
the current stage. The overall readiness deadlines and the existing
recognized wizard and restart handling still apply. The XP readiness
path keeps its existing behavior.

Replay all archived round 1 through 9 frames with explicit desktop and
non-desktop labels. Test pointer, clock and icon-label changes and
overlay archived dialogs on a shell with its taskbar visible. Exercise
unknown-frame expiry, changing frames, known pages and the original
readiness deadlines on a simulated clock. Run the host checks and
stage the 98 SE cold and snapshot jobs for a live reading.
