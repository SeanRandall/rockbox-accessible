DOUBLETALK_DIR := $(ROOTDIR)/lib/doubletalk
DOUBLETALK_SOURCE ?= $(ROOTDIR)/../../lib/DoubleTalk/src
DOUBLETALK_BUILD := $(BUILDDIR)/lib/doubletalk
DOUBLETALK_NAMES := rb_doubletalk doubletalk_board dtalk mame/i186 mame/i86 shim/emu
DOUBLETALK_OBJECTS := $(addprefix $(DOUBLETALK_BUILD)/,$(addsuffix .o,$(DOUBLETALK_NAMES)))
DOUBLETALK_LIB := $(BUILDDIR)/lib/libdoubletalk.a

CXX := $(patsubst %gcc,%g++,$(CC))
DOUBLETALK_FLAGS := $(filter-out -std=% -Wstrict-prototypes -Wmissing-prototypes -Wno-pointer-sign -Wno-override-init,$(GCCOPTS)) \
    -std=gnu++2a -O3 -DNDEBUG -DDTALK_RESAMP_HALF=4 \
    -ffunction-sections -fdata-sections \
    -fno-unwind-tables -fno-asynchronous-unwind-tables \
    -I$(BUILDDIR) -I$(ROOTDIR)/firmware/export \
    -I$(DOUBLETALK_DIR) -I$(ROOTDIR)/lib/espeak \
    -I$(DOUBLETALK_SOURCE) -I$(DOUBLETALK_SOURCE)/shim \
    -I$(DOUBLETALK_SOURCE)/mame

CORE_LIBS += $(DOUBLETALK_LIB)
# HiByOS does not provide the GNU C++ runtime.  Embed it in the Rockbox
# executable while retaining the device's normal shared C/ALSA libraries.
GLOBAL_LDOPTS += -Wl,-Bstatic -lstdc++ -Wl,-Bdynamic -lm -static-libgcc
INCLUDES += -I$(ROOTDIR)/lib/espeak

.PHONY: espeak doubletalk
espeak: doubletalk
doubletalk: $(DOUBLETALK_LIB)

$(DOUBLETALK_LIB): $(DOUBLETALK_OBJECTS)
	$(SILENT)mkdir -p $(dir $@)
	$(SILENT)$(AR) rcs $@ $(DOUBLETALK_OBJECTS)

$(DOUBLETALK_BUILD)/rb_doubletalk.o: $(DOUBLETALK_DIR)/rb_doubletalk.cpp $(DOUBLETALK_DIR)/doubletalk.make
	$(SILENT)mkdir -p $(dir $@)
	$(SILENT)$(CXX) $(DOUBLETALK_FLAGS) -MMD -MP -c $< -o $@

$(DOUBLETALK_BUILD)/%.o: $(DOUBLETALK_SOURCE)/%.cpp $(DOUBLETALK_DIR)/doubletalk.make
	$(SILENT)mkdir -p $(dir $@)
	$(SILENT)$(CXX) $(DOUBLETALK_FLAGS) -MMD -MP -c $< -o $@

-include $(DOUBLETALK_OBJECTS:.o=.d)
