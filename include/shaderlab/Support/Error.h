//===- Error.h ------------------------------------------------------------===//
//
// Minimal LLVM-style error handling for shaderlab.
//
//===----------------------------------------------------------------------===//
#ifndef SHADERLAB_SUPPORT_ERROR_H
#define SHADERLAB_SUPPORT_ERROR_H

#include <cassert>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>

namespace shaderlab {

/// Represents an error condition. A default-constructed Error is a success.
/// Errors carry a message and are cheap to copy.
class Error {
public:
  /// Creates a success value.
  Error() = default;

  /// Creates an error with the given message.
  explicit Error(std::string message)
      : message(std::make_shared<std::string>(std::move(message))) {}

  /// True when this is a success.
  bool operator!() const {
    return !message;
  }

  /// True when this is an error.
  explicit operator bool() const {
    return static_cast<bool>(message);
  }

  /// The error message, or the empty string for success.
  const std::string &errorMessage() const {
    static const std::string empty;
    return message ? *message : empty;
  }

  std::string toString() const {
    return message ? *message : std::string();
  }

  static Error success() {
    return Error();
  }

private:
  std::shared_ptr<std::string> message;
};

/// Creates an Error from a message.
inline Error makeError(std::string message) {
  return Error(std::move(message));
}

/// Holds either a value of type T or an Error.
template <typename T> class Expected {
public:
  Expected(T value) : storage(std::move(value)) {} // NOLINT

  Expected(Error err) : storage(std::move(err)) {} // NOLINT

  Expected(Expected &&) = default;
  Expected &operator=(Expected &&) = default;
  Expected(const Expected &) = default;
  Expected &operator=(const Expected &) = default;

  bool hasValue() const {
    return storage && std::holds_alternative<T>(*storage);
  }

  /// True when the expected value is present.
  explicit operator bool() const {
    return hasValue();
  }

  T &get() {
    assert(hasValue() && "Expected has an error, not a value");
    return std::get<T>(*storage);
  }

  const T &get() const {
    assert(hasValue() && "Expected has an error, not a value");
    return std::get<T>(*storage);
  }

  T &operator*() {
    return get();
  }
  const T &operator*() const {
    return get();
  }
  T *operator->() {
    return &get();
  }
  const T *operator->() const {
    return &get();
  }

  /// Returns the error, or a success value when a value is present.
  /// Moves the stored error out; the Expected is left empty afterwards.
  Error takeError() {
    if (!storage)
      return Error::success();
    if (std::holds_alternative<T>(*storage))
      return Error::success();
    Error err = std::get<Error>(*std::move(storage));
    storage.reset();
    return err;
  }

private:
  std::optional<std::variant<T, Error>> storage;
};

} // namespace shaderlab

#endif // SHADERLAB_SUPPORT_ERROR_H
