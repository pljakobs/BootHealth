.. highlight:: text

BootHealth boot-partition-management sample
===========================================

This is a Sming application demonstrating ``BootPartition``, ``IBootPartitionSelector``,
``IRebooter`` and ``requestRestart(PartitionSwitch)``.

It is based on the `SmingSkeletonApp <https://github.com/SmingHub/SmingSkeletonApp>`_
layout and builds for ``Host``, ``Esp8266``, ``Esp32`` and ``esp32c3``
(``SMING_ARCH=Esp32 SMING_SOC=esp32c3``).

Getting Started
---------------

Install the Sming framework first (see the `Sming documentation
<https://sming.readthedocs.io/en/latest/getting-started/index.html>`_), set
``SMING_HOME`` and build with::

   make SMING_ARCH=Host

Run the host build headless::

   ./out/Host/debug/firmware/app --nonet --pause=0 --exitpause=0 --loopcount=1

Directory Layout
----------------

The layout follows the skeleton application::

   |_ boot-partition-management/
      |_ Makefile                   Just includes project.mk. Use it as it is without any modifications
      |_ component.mk               Application-specific configuration
      |_ Kconfig                    Graphical menu configuration
      |_ app/
      |     |_ application.cpp      Sample logic
      |_ libs/                      Third-party libraries (BootHealth as git submodule)
      |     |_ .patches             Patches to third-party libraries
      |_ src/                       Additional application code (fakes.h)
      |     |_ Arch/                Architecture specific code (selected via SMING_ARCH)
      |_ tests/                     Tests
      |_ out/                       Generated build output

Tests
-----

Run all BootHealth samples as host tests from the library root::

   sh samples/run.sh
