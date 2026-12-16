COMPONENT_SRCDIRS := src src/Arch/$(SMING_ARCH)
COMPONENT_INCDIRS := include
COMPONENT_DEPENDS :=

ifeq ($(SMING_ARCH), Esp32)
    # Sming does not export the espcoredump headers; the ESP32 adapter reads the
    # flash coredump summary directly.
    COMPONENT_INCDIRS += \
        $(IDF_PATH)/components/espcoredump/include \
        $(IDF_PATH)/components/espcoredump/include/port/$(if $(IDF_TARGET_ARCH_RISCV),riscv,xtensa)
endif
