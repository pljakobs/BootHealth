# BootHealth host test application build configuration.
#
# The test suite is a Sming Host application so CI exercises the library
# through the same component.mk path selection (src/Arch/$(SMING_ARCH))
# that real firmware uses.

export COMPONENT_SEARCH_DIRS := $(CURDIR)/libs

SUPPORTED_ARCH := Host

ifneq (,$(SUPPORTED_ARCH))
	ifeq (,$(filter $(SMING_ARCH),$(SUPPORTED_ARCH)))
		$(error "Unsupported platform. Supported: $(SUPPORTED_ARCH)")
	endif
endif

COMPONENT_SRCDIRS := app

# BootHealth itself, checked out under libs/BootHealth.
COMPONENT_DEPENDS += BootHealth