#ifndef PREFERENCES_H
#define PREFERENCES_H

#include <stdint.h>
#include <string>
#include <map>

class Preferences {
public:
    bool begin(const char *name, bool read_only) {
        (void)name;
        (void)read_only;
        begun_ = true;
        return true;
    }

    bool isKey(const char *key) const {
        return store_.find(key) != store_.end();
    }

    uint8_t getUChar(const char *key, uint8_t def) const {
        auto it = store_.find(key);
        return it == store_.end() ? def : (uint8_t)it->second;
    }

    bool putUChar(const char *key, uint8_t v) {
        store_[key] = v;
        return true;
    }

    bool getBool(const char *key, bool def) const {
        auto it = store_.find(key);
        return it == store_.end() ? def : (it->second != 0);
    }

    bool putBool(const char *key, bool v) {
        store_[key] = v ? 1u : 0u;
        return true;
    }

    uint32_t getUInt(const char *key, uint32_t def) const {
        auto it = store_.find(key);
        return it == store_.end() ? def : it->second;
    }

    bool putUInt(const char *key, uint32_t v) {
        store_[key] = v;
        return true;
    }

private:
    bool begun_ = false;
    std::map<std::string, uint32_t> store_;
};

#endif
