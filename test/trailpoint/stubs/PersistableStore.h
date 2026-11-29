#pragma once
// Host stand-in for lib/Serialization/PersistableStore.h: same CRTP surface,
// saves to memory so tests can round-trip trail.json.
#include <ArduinoJson.h>

#include <string>

class PersistableStoreBase {
 public:
  static inline std::string lastSaved;
  static inline int saves = 0;
  static bool readDocFromFile(const char*, JsonDocument& doc) { return !deserializeJson(doc, lastSaved); }

 protected:
  void requestResave() {}
};

template <typename T>
class PersistableStore : public PersistableStoreBase {
 public:
  static T& getInstance() {
    static T instance;
    return instance;
  }
  bool saveToFile() const {
    JsonDocument doc;
    static_cast<const T*>(this)->toJson(doc);
    lastSaved.clear();
    serializeJson(doc, lastSaved);
    saves++;
    return true;
  }
  bool loadFromFile() {
    JsonDocument doc;
    if (deserializeJson(doc, lastSaved)) return false;
    return static_cast<T*>(this)->fromJson(doc.as<JsonVariantConst>());
  }
};
