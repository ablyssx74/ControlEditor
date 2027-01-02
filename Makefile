# Haiku and RenkuOS:  make
# V\OS:               make VOS=/path/to/Vitruvian
# A build belongs to the OS it was made on: the look subclasses a private class.

OUT ?= out
CXXFLAGS ?= -O2 -g
# the About window shows it
CXXFLAGS += -DAPP_VERSION=\"v$(shell cat VERSION)\"
CXXFLAGS += -fPIC -Wall -Wno-multichar
# see the comment in it
CXXFLAGS += -include src/Names.h
# 32 bit Haiku builds most programs with gcc 2.95, which knows neither of these
ifneq ($(shell $(CXX) -dumpversion | cut -c1-2),2.)
CXXFLAGS += -std=c++17 -Wextra -Wno-unused-parameter
endif

ifdef VOS
# V\OS keeps its headers in the source tree
CXXFLAGS += $(VOS_FLAGS) -I$(VOS)/headers/private/interface
LOOK_LIBS = -L/system/lib -lbe -lroot
APP_LIBS = -L/system/lib -lbe -lroot -ltranslation -ltracker
else
CXXFLAGS += -I/boot/system/develop/headers/private/interface
LOOK_LIBS = -lbe
APP_LIBS = -lbe -ltranslation -ltracker
endif

all: $(OUT)/ControlEditor $(OUT)/ControlEditorLook

# the icon and signature go into the program as resources, and from there into its attributes
$(OUT)/ControlEditor: src/Editor.cpp src/Views.cpp src/Apply.cpp src/CompareWindow.cpp src/MarkWindow.cpp src/ShapeWindow.cpp src/EditorLook.cpp src/Motion.cpp src/Theme.cpp src/*.h $(OUT)/ControlEditor.rsrc | $(OUT)
	$(CXX) $(CXXFLAGS) $(filter %.cpp,$^) -o $@ $(APP_LIBS)
	xres -o $@ $(OUT)/ControlEditor.rsrc
ifdef VOS
	resattr -m -O -o $@ $@
endif
	mimeset -f $@

$(OUT)/ControlEditor.rsrc: src/ControlEditor.rdef | $(OUT)
	rc -o $@ $<

$(OUT)/ControlEditorLook: src/AddOn.cpp src/EditorLook.cpp src/Motion.cpp src/Theme.cpp src/*.h | $(OUT)
	$(CXX) $(CXXFLAGS) -shared -Wl,-Bsymbolic $(filter %.cpp,$^) -o $@ $(LOOK_LIBS)

$(OUT):
	mkdir -p $(OUT)

# a package of what is in $(OUT): hpkg on Haiku and RenkuOS, deb on V\OS
hpkg: all
	sh packaging/make-hpkg.sh $(OUT)

deb: all
	sh packaging/make-deb.sh $(OUT)

clean:
	rm -rf $(OUT)
