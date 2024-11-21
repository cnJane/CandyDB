//
// Created by liu on 18-10-23.
//

#include "Table.h"

#include <iomanip>
#include <iostream>
#include <sstream>

#include "Database.h"

void Table::lock_read() {
  std::lock_guard<std::mutex> lock(access_mutex);
  ++read_count;
}

void Table::unlock_read() {
  std::lock_guard<std::mutex> lock(access_mutex);
  if (--read_count == 0) {
    read_cv.notify_one();
  }
}

void Table::lock_write() {
  std::unique_lock<std::mutex> lock(access_mutex);
  write_mutex.lock();
  read_cv.wait(lock, [this] { 
    return read_count == 0; 
  });
}

void Table::unlock_write() {
  write_mutex.unlock();
}

Table::FieldIndex
Table::getFieldIndex(const Table::FieldNameType &field) const {
  try {
    return this->fieldMap.at(field);
  } catch (const std::out_of_range &e) {
    throw TableFieldNotFound(R"(Field name "?" doesn't exists.)"_f % (field));
  }
}

void Table::insertByIndex(const KeyType &key, std::vector<ValueType> &&data) {
  if (this->keyMap.find(key) != this->keyMap.end()) {
    std::string const err = "In Table \"" + this->tableName + "\" : Key \"" +
                            key + "\" already exists!";
    throw ConflictingKey(err);
  }
  this->keyMap.emplace(key, this->data.size());
  this->data.emplace_back(key, data);
}

Table::Object::Ptr Table::operator[](const Table::KeyType &key) {
  auto it = keyMap.find(key);
  if (it == keyMap.end()) {
    // not found
    return nullptr;
  } else {
    return createProxy(
        data.begin() +
            static_cast<std::vector<Table::Datum>::difference_type>(it->second),
        this);
  }
}

Table::ConstObject::Ptr Table::operator[](const Table::KeyType &key) const {
  auto it = keyMap.find(key);
  if (it == keyMap.end()) {
    // not found
    return nullptr;
  } else {
    return createProxy(
        data.begin() +
            static_cast<std::vector<Table::Datum>::difference_type>(it->second),
        this);
  }
}

std::ostream &operator<<(std::ostream &os, const Table &table) {
  const int width = 10;
  std::stringstream buffer;
  buffer << table.tableName << "\t" << (table.fields.size() + 1) << "\n";
  buffer << std::setw(width) << "KEY";
  for (const auto &field : table.fields) {
    buffer << std::setw(width) << field;
  }
  buffer << "\n";
  auto numFields = table.fields.size();
  for (const auto &datum : table.data) {
    buffer << std::setw(width) << datum.key;
    for (decltype(numFields) i = 0; i < numFields; ++i) {
      buffer << std::setw(width) << datum.datum[i];
    }
    buffer << "\n";
  }
  return os << buffer.str();
}

Table::SizeType Table::DeleteRows(const std::vector<bool> &delete_flag) {
  Table::SizeType counter = 0;
  std::vector<Datum> new_data;
  std::unordered_map<KeyType, SizeType> new_keyMap;
  for (size_t i = 0; i < delete_flag.size(); i++) {
    if (!delete_flag[i]) {
      new_keyMap.emplace(data[i].key, new_data.size());
      new_data.emplace_back(data[i]);
    } else {
      counter++;
    }
  }
  data = std::move(new_data);
  keyMap = std::move(new_keyMap);
  return counter;
}

void Table::DuplicateRow(size_t index) {
  auto new_key = data[index].key + "_copy";
  this->keyMap.emplace(new_key, this->data.size());
  this->data.emplace_back(new_key, data[index].datum);
}

Table::SizeType Table::DuplicateRows(const std::vector<bool> &duplicate_flags) {
  Table::SizeType counter = 0;
  for (size_t i = 0; i < duplicate_flags.size(); i++) {
    if (duplicate_flags[i]) {
      auto new_key = data[i].key + "_copy";
      keyMap.emplace(new_key, data.size());
      data.emplace_back(new_key, data[i].datum);
      counter++;
    }
  }
  return counter;
}