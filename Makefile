export CLICOLOR_FORCE := 1
export FORCE_COLOR    := 1

DEBUG := 0
# DEBUG := 1

ifeq ($(DEBUG),1)
ARGS := -ggdb3 -Og
else
ARGS := -O3
endif

CBMTEST       := cbmtest
LIBCBMTEST    := lib$(CBMTEST)
MAJOR_VERSION := 1
MINOR_VERSION := 0
PATCH_VERSION := 0
VERSION       := $(MAJOR_VERSION).$(MINOR_VERSION).$(PATCH_VERSION)

BUILD_DIR    := build
INCLUDE      := include
INC_DIR      := $(INCLUDE)/$(CBMTEST)
SRC_DIR      := src
SHARE        := share
SHARE_DIR    := $(SHARE)/$(CBMTEST)
TEST_DIR     := test
FIXTURES_DIR := fixtures
PREFIX       := $(DESTDIR)/usr

DIRS  := $(BUILD_DIR) $(PREFIX)/lib64
INC   := $(foreach DIR,$(DIRS),-I$(INCLUDE))
LIB   := $(foreach DIR,$(DIRS),-L$(DIR))
EMPTY :=
SPACE := $(EMPTY) $(EMPTY)
LD_LIBRARY_PATH := $(subst $(SPACE),:,$(DIRS))
MAKEFLAGS       += --jobs $(shell nproc)

DEBUG_SUFFIX := $(if $(findstring 1,$(DEBUG)),D,)

CBMTEST_LDFLAGS := -lboost_filesystem -lboost_system -lcbmtest$(DEBUG_SUFFIX)

CXX      := g++
CXXFLAGS := -fdiagnostics-color=always -g -m64 -std=c++23 -Wextra
CC_OPTS  := $(INC) -m64 -Wall -Werror $(ARGS) -MMD -MP
CC_LIBS  := $(LIB) -m64 -rdynamic -lc -lm $(CBMTEST_LDFLAGS)

INSTALL_INC   := $(PREFIX)/$(INC_DIR)
INSTALL_LIB   := $(PREFIX)/lib64
INSTALL_SHARE := $(PREFIX)/$(SHARE_DIR)

IWYU       ?= include-what-you-use
IWYU_FLAGS ?= -Xiwyu --error=1 -Xiwyu --no_fwd_decls

FILES    := $(wildcard $(SRC_DIR)/*.cpp)
SRCS     := $(patsubst $(SRC_DIR)/%,$(SRC_DIR)/%,$(FILES))
OBJS     := $(patsubst $(SRC_DIR)/%.cpp,$(BUILD_DIR)/%.o,$(FILES))
OBJSD    := $(patsubst %.o,%D.o,$(OBJS))
DEPS     := $(OBJS:.o=.d)
DEPSD    := $(OBJSD:.o=.d)
HEADERS  := $(wildcard $(INC_DIR)/*.h)
SHARES   := $(wildcard $(SHARE_DIR)/*.bin)
TESTS    := $(wildcard $(TEST_DIR)/*.cpp)
FIXTURES := $(wildcard $(FIXTURES_DIR)/*)

HEADER_NAMES    := $(foreach HEADER,$(HEADERS),$(notdir $(HEADER)))
INSTALL_HEADERS := $(foreach HEADER_NAME,$(HEADER_NAMES),$(INSTALL_INC)/$(HEADER_NAME))

SHARE_NAMES    := $(foreach SHARE,$(SHARES),$(notdir $(SHARE)))
INSTALL_SHARES := $(foreach SHARE_NAME,$(SHARE_NAMES),$(INSTALL_SHARE)/$(SHARE_NAME))

TEST     := test
TEST_EXE := $(BUILD_DIR)/$(TEST)
TEST_CPP := $(TEST_DIR)/$(TEST).cpp

RPMBUILD         := $(HOME)/rpmbuild
RPMBUILD_SOURCES := $(RPMBUILD)/SOURCES
RPMBUILD_SPECS   := $(RPMBUILD)/SPECS
RPMBUILD_SRPMS   := $(RPMBUILD)/SRPMS
RPMLINT          := rpmlint -c $(CURDIR)/libcbmtest.rpmlintrc

DIST        := $(LIBCBMTEST)-$(VERSION)
DIST_SPEC   := $(LIBCBMTEST).spec
DIST_TAR_GZ := $(DIST).tar.gz
RPMS        := $(shell rpm --eval '%{_rpmdir}/%{_arch}')/$(LIBCBMTEST)-*.rpm
SRPMS       := $(RPMBUILD_SRPMS)/$(LIBCBMTEST)-$(VERSION)-*.src.rpm

LOCAL_DEBUG_SUFFIX := $(if $(findstring 1,$(LOCAL_DEBUG)),D,)

define define_rules
$(eval LOCAL_DEBUG := $(1))
$(eval LOCAL_DEBUG_SUFFIX := $(if $(findstring 1,$(LOCAL_DEBUG)),D,))

$(eval LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO_VERSION := $(LIBCBMTEST)$(LOCAL_DEBUG_SUFFIX).so.$(VERSION))
$(eval LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO_MAJOR   := $(LIBCBMTEST)$(LOCAL_DEBUG_SUFFIX).so.$(MAJOR_VERSION))
$(eval LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO         := $(LIBCBMTEST)$(LOCAL_DEBUG_SUFFIX).so)

$(eval BUILD_LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO_VERSION := $(BUILD_DIR)/$(LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO_VERSION))
$(eval BUILD_LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO_MAJOR   := $(BUILD_DIR)/$(LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO_MAJOR))
$(eval BUILD_LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO         := $(BUILD_DIR)/$(LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO))

$(eval LOCAL_OBJS_NAME := OBJS$(LOCAL_DEBUG_SUFFIX))
$(eval LOCAL_OBJS      := $($(LOCAL_OBJS_NAME)))

ifeq ($(LOCAL_DEBUG),$(DEBUG))
all: $(BUILD_LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO) $(BUILD_LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO_MAJOR) $(BUILD_LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO_VERSION)
else
all: $(BUILD_LIBCBMTEST_SO) $(BUILD_LIBCBMTEST_SO_MAJOR) $(BUILD_LIBCBMTEST_SO_VERSION)
endif

$$(BUILD_LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO_VERSION): LDFLAGS += -Wl,-soname,$(LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO_MAJOR)

$(BUILD_LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO_VERSION): $(LOCAL_OBJS)
	$(CXX) $(CXXFLAGS) $(CC_OPTS) $$(LDFLAGS) -fPIC -shared -o $$@ $$^
ifneq ($(LOCAL_DEBUG),1)
	strip $$@
endif

$(BUILD_LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO_MAJOR): $(BUILD_LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO_VERSION)
	ln -nfrs $$< $$@

$(BUILD_LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO): $(BUILD_LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO_MAJOR)
	ln -nfrs $$< $$@

$(eval DISTCLEAN_NAMES += $(BUILD_LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO_VERSION) $(BUILD_LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO_MAJOR) $(BUILD_LIBCBMTEST$(LOCAL_DEBUG_SUFFIX)_SO))
endef

.PHONY: analyse check clean cppcheck dist distclean install iwyu lint mock uninstall verify

# Define rules in a normal mode:
$(eval $(call define_rules,0))
# Define rules in a debug mode:
$(eval $(call define_rules,1))

.DEFAULT_GOAL := all

-include $(DEPS)
-include $(DEPSD)

$(BUILD_DIR):
	mkdir -vp $@

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(CC_OPTS) -fPIC -c -o $@ $<

$(BUILD_DIR)/%D.o: $(SRC_DIR)/%.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(CC_OPTS) -fPIC -c -o $@ $<

$(TEST_EXE): $(TEST_CPP) | all
	$(CXX) $(CXXFLAGS) $(CC_OPTS) -o $@ $< $(CC_LIBS)
	$(if $(findstring 1,$(DEBUG)),,strip $@)

analyse:
	$(MAKE) cppcheck
	$(MAKE) iwyu
	$(MAKE) lint

check: $(TEST_EXE)
	LD_LIBRARY_PATH="$(CURDIR)/$(BUILD_DIR)" XDG_DATA_HOME="$(CURDIR)/$(SHARE)" ./$< --force-colors=true

cppcheck:
	cppcheck --std=c++23 .

debug: $(TEST_EXE)
	LD_LIBRARY_PATH=$(BUILD_DIR) gdb --args ./$<

dist: $(DIST_SPEC)
	cp -v $(word 1,$^) $(RPMBUILD_SPECS)/$(DIST_SPEC)
	$(RPMLINT) $(RPMBUILD_SPECS)/$(DIST_SPEC)
	mkdir -vp $(DIST)
	cp LICENSE.md Makefile README.md $(DIST)/
	mkdir -vp $(DIST)/$(INC_DIR)
	cp $(HEADERS) $(DIST)/$(INC_DIR)/
	mkdir -vp $(DIST)/$(SRC_DIR)
	cp $(SRCS) $(DIST)/$(SRC_DIR)/
	mkdir -vp $(DIST)/$(SHARE_DIR)
	cp $(SHARES) $(DIST)/$(SHARE_DIR)/
	mkdir -vp $(DIST)/$(TEST_DIR)
	cp $(TESTS) $(DIST)/$(TEST_DIR)/
	mkdir -vp $(DIST)/$(FIXTURES_DIR)
	cp $(FIXTURES) $(DIST)/$(FIXTURES_DIR)/
	tar --create --file $(RPMBUILD_SOURCES)/$(DIST_TAR_GZ) --gzip --verbose $(DIST)
	rm -rf $(DIST)
	rpmbuild -ba --clean --rmsource --rmspec $(RPMBUILD_SPECS)/$(DIST_SPEC)
	$(RPMLINT) $(RPMS)
	$(RPMLINT) $(SRPMS)
	rpmsign --addsign $(RPMS) $(SRPMS)
	rpm --checksig $(RPMS) $(SRPMS)

$(INSTALL_INC) $(INSTALL_LIB) $(INSTALL_SHARE):
	mkdir -vp $@

install: $(INSTALL_INC) $(INSTALL_LIB) $(INSTALL_SHARE)
	install -m 0644 $(HEADERS) $(INSTALL_INC)
	install -m 0644 $(SHARES) $(INSTALL_SHARE)
	install -m 0755 $(BUILD_LIBCBMTEST$(DEBUG_SUFFIX)_SO_VERSION) $(INSTALL_LIB)
ifeq ($(DESTDIR),)
	ln -nfrs $(INSTALL_LIB)/$(LIBCBMTEST$(DEBUG_SUFFIX)_SO_VERSION) $(INSTALL_LIB)/$(LIBCBMTEST$(DEBUG_SUFFIX)_SO_MAJOR)
	ln -nfrs $(INSTALL_LIB)/$(LIBCBMTEST$(DEBUG_SUFFIX)_SO_MAJOR) $(INSTALL_LIB)/$(LIBCBMTEST$(DEBUG_SUFFIX)_SO)
else
	install -m 0755 $(BUILD_LIBCBMTEST$(DEBUG_SUFFIX)_SO_MAJOR) $(INSTALL_LIB)
	install -m 0755 $(BUILD_LIBCBMTEST$(DEBUG_SUFFIX)_SO) $(INSTALL_LIB)
endif

iwyu:
	$(MAKE) --always-make --keep-going --output-sync CXX="$(IWYU)" CXXFLAGS="$(CXXFLAGS) $(CC_OPTS) $(IWYU_FLAGS)" $(OBJS)

lint:
	cpplint --recursive .

mock:
	mock -r fedora-$(shell rpm --eval '%{fedora}')-$(shell rpm --eval '%{_arch}') $(RPMBUILD_SRPMS)/$(LIBCBMTEST)-$(VERSION)-*.src.rpm

uninstall:
	$(RM) $(INSTALL_HEADERS)
	$(RM) $(INSTALL_SHARES)
	$(RM) $(INSTALL_LIB)/$(LIBCBMTEST$(DEBUG_SUFFIX)_SO)
	$(RM) $(INSTALL_LIB)/$(LIBCBMTEST$(DEBUG_SUFFIX)_SO_MAJOR)
	$(RM) $(INSTALL_LIB)/$(LIBCBMTEST$(DEBUG_SUFFIX)_SO_VERSION)
	rmdir $(INSTALL_INC)
	rmdir $(INSTALL_SHARE)

verify:
	$(MAKE) analyse
	$(MAKE) check

clean:
	$(RM) $(OBJS)
	$(RM) $(OBJSD)
	$(RM) $(DEPS)
	$(RM) $(DEPSD)
	$(RM) $(BUILD_DIR)/$(TEST).d
	$(RM) $(BUILD_DIR)/$(TEST).o
	$(RM) $(TEST_EXE)

distclean:
	$(MAKE) clean
	$(RM) $(DISTCLEAN_NAMES)
	rmdir $(BUILD_DIR)
