## BootHealth sample application build configuration.

export COMPONENT_SEARCH_DIRS := $(CURDIR)/libs

SUPPORTED_ARCH := Host Esp32 Esp8266

ifneq (,$(SUPPORTED_ARCH))
	ifeq (,$(filter $(SMING_ARCH),$(SUPPORTED_ARCH)))
		$(error "Unsupported platform. Supported: $(SUPPORTED_ARCH)")
	endif
endif

COMPONENT_SRCDIRS := \
    app \
    src \
    src/Arch/$(SMING_ARCH)

COMPONENT_INCDIRS := $(COMPONENT_SRCDIRS)

# BootHealth itself, checked out under libs/BootHealth.
COMPONENT_DEPENDS += BootHealth

