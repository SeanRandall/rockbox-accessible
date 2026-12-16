DOUBLETALK_DIR := $(ROOTDIR)/lib/doubletalk
DOUBLETALK_SOURCE := $(DOUBLETALK_DIR)/core
DOUBLETALK_BUILD := $(BUILDDIR)/lib/doubletalk
DOUBLETALK_NAMES := rb_doubletalk doubletalk_board dtalk mame/i186 mame/i86 shim/emu
DOUBLETALK_OBJECTS := $(addprefix $(DOUBLETALK_BUILD)/,$(addsuffix .o,$(DOUBLETALK_NAMES)))
DOUBLETALK_LIB := $(BUILDDIR)/lib/libdoubletalk.a

DOUBLETALK_CXX ?= $(patsubst %gcc,%g++,$(CC))
DOUBLETALK_FLAGS := $(filter-out -std=% -Wstrict-prototypes -Wmissing-prototypes -Wno-pointer-sign -Wno-override-init,$(GCCOPTS)) \
    -std=gnu++2a -O3 -DNDEBUG -DDTALK_RESAMP_HALF=4 \
    -ffunction-sections -fdata-sections \
    -fno-unwind-tables -fno-asynchronous-unwind-tables \
    -I$(BUILDDIR) -I$(ROOTDIR)/firmware/export \
    -I$(DOUBLETALK_DIR) -I$(ROOTDIR)/lib/espeak \
    -I$(DOUBLETALK_SOURCE) -I$(DOUBLETALK_SOURCE)/shim \
    -I$(DOUBLETALK_SOURCE)/mame

CORE_LIBS += $(DOUBLETALK_LIB)
# Hosted HiByOS images do not provide the GNU C++ runtime. Native targets use
# the cross-toolchain's static runtime as part of the Rockbox image.
ifeq ($(APP_TYPE),)
GLOBAL_LDOPTS += -lstdc++ -lm -lgcc
else
GLOBAL_LDOPTS += -Wl,-Bstatic -lstdc++ -Wl,-Bdynamic -lm -static-libgcc
endif
INCLUDES += -I$(ROOTDIR)/lib/espeak

.PHONY: espeak doubletalk
espeak: doubletalk
doubletalk: $(DOUBLETALK_LIB)

$(DOUBLETALK_LIB): $(DOUBLETALK_OBJECTS)
	$(SILENT)mkdir -p $(dir $@)
	$(SILENT)$(AR) rcs $@ $(DOUBLETALK_OBJECTS)

$(DOUBLETALK_BUILD)/rb_doubletalk.o: $(DOUBLETALK_DIR)/rb_doubletalk.cpp $(DOUBLETALK_DIR)/doubletalk.make
	$(SILENT)mkdir -p $(dir $@)
	$(SILENT)$(DOUBLETALK_CXX) $(DOUBLETALK_FLAGS) -MMD -MP -c $< -o $@

$(DOUBLETALK_BUILD)/%.o: $(DOUBLETALK_SOURCE)/%.cpp $(DOUBLETALK_DIR)/doubletalk.make
	$(SILENT)mkdir -p $(dir $@)
	$(SILENT)$(DOUBLETALK_CXX) $(DOUBLETALK_FLAGS) -MMD -MP -c $< -o $@

-include $(DOUBLETALK_OBJECTS:.o=.d)
