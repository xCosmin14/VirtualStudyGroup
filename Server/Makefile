CXX      := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -O3 -g -I. -MMD -MP
LDFLAGS  := -pthread
LDLIBS   := -lsqlite3

TARGET    := api_server
BUILD_DIR := build

SRCS := main.cpp \
        accounts/accounts.cpp \
        chat_aux/chat_aux.cpp \
        chat_main/chat_main.cpp \
        db_utils/db_utils.cpp \
		db_utils/queries.cpp \
        file_transfer/file_transfer.cpp \
        socket_utils/socket_utils.cpp 

OBJS := $(SRCS:%.cpp=$(BUILD_DIR)/%.o)
DEPS := $(OBJS:.o=.d)

.PHONY: all run clean rebuild db

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(OBJS) -o $@ $(LDFLAGS) $(LDLIBS)

$(BUILD_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

-include $(DEPS)

run: all
	./$(TARGET)

db:
	rm -f db_utils/VSG.db db_utils/VSG.db-wal db_utils/VSG.db-shm
	sqlite3 db_utils/VSG.db < db_utils/schema.sql

clean:
	rm -rf $(BUILD_DIR) $(TARGET)

rebuild: clean all