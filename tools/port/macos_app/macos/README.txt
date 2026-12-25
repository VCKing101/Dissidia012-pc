Dissidia 012 PC port for macOS (Apple Silicon)
==============================================

macOS is supported but untested: nobody has played the game on a Mac yet.
If you try it, please say how it went, good or bad:

    https://github.com/VCKing101/Dissidia012-pc/issues
    https://discord.gg/9GrbdQwPbS

It has no game in it. You need the disc image (.iso) of a copy you own.

Needs: a Mac with Apple Silicon (M1 or newer), macOS @MINIMUM_SYSTEM_VERSION@ or newer, and
Apple's free Command Line Tools. To install those, open Terminal, type

    xcode-select --install

and press Return.


Install
-------

Move Dissidia012 into Applications. You can ignore the other files here,
such as recomplauncher.json.

This build is not notarized by Apple, so the first time you open it macOS
says it cannot verify the developer. Choose Done, then:

  1. Open System Settings > Privacy & Security.
  2. Scroll down to the message about Dissidia012 and click "Open Anyway".
  3. Confirm with your password or Touch ID.

The first start asks for your disc image and makes the game's code from it.
That takes several minutes, once.


Your files
----------

Saves, settings, mods and logs are in

    Library/Application Support/Dissidia012-PC

in your home folder, or in recompdata in the game's own folder when
RecompLauncher installed it. For a bug report, send data/logs/D012Native.log and
game-code-build.log from there. Never send game files.

Third-party software and its licenses are in
Dissidia012.app/Contents/Resources/licenses/
