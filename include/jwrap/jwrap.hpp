
#pragma once

#include "yyjson/yyjson.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <initializer_list>
#include <limits>
#include <map>
#include <memory>
#include <new>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace jw
{

	// ============================================================
	// Exceptions
	// ============================================================

	class error : public std::runtime_error
	{
	public:
		using std::runtime_error::runtime_error;
	};

	class parse_error : public error
	{
	public:
		using error::error;
	};

	class type_error : public error
	{
	public:
		using error::error;
	};

	class missing_key : public error
	{
	public:
		using error::error;
	};

	enum class e_read_flag : uint8_t
	{
		none = YYJSON_READ_NOFLAG,
		allow_trailing_commas = YYJSON_READ_ALLOW_TRAILING_COMMAS,
		allow_comments = YYJSON_READ_ALLOW_COMMENTS,
		allow_comments_and_trailing_commas = YYJSON_READ_ALLOW_COMMENTS | YYJSON_READ_ALLOW_TRAILING_COMMAS,
	};

	enum class e_write_flag : uint8_t
	{
		compact = YYJSON_WRITE_NOFLAG,
		pretty = YYJSON_WRITE_PRETTY,
		pretty_two_spaces = YYJSON_WRITE_PRETTY_TWO_SPACES,
	};

	template <class T> struct is_optional : std::false_type
	{
	};

	template <class T> struct is_optional<std::optional<T>> : std::true_type
	{
	};

	template <class T> inline constexpr bool is_optional_v = is_optional<std::remove_cv_t<std::remove_reference_t<T>>>::value;

	// ============================================================
	// Document ownership
	// ============================================================

	struct Doc
	{
		yyjson_mut_doc* ptr = nullptr;

		Doc() : ptr(yyjson_mut_doc_new(nullptr))
		{
			if (ptr == nullptr) throw std::bad_alloc();
		}

		Doc(Doc&&) = delete;
		Doc& operator=(Doc&&) = delete;
		explicit Doc(yyjson_mut_doc* p) : ptr(p)
		{
			if (ptr == nullptr) throw std::bad_alloc();
		}

		~Doc()
		{
			if (ptr != nullptr) yyjson_mut_doc_free(ptr);
		}

		Doc(const Doc&) = delete;
		Doc& operator=(const Doc&) = delete;
	};

	// ============================================================
	// Forward declarations
	// ============================================================

	class Value;

	template <class T, class Enable = void> struct Converter;

	template <class T> struct StructTraits;

	template <class T> struct ArrayTraits;

	template <class T> struct EnumTraits;

	template <class T> struct VariantTraits;

	// Encode a C++ value. Built-ins include string, filesystem path, bool, numbers, nullptr, optional, vector, set, array, C array, map, and vector of pairs.
	// Registered types and Converter<T> work too.
	template <class T> Value to_value(const T& value);

	// Decode value as T. Read a C array with read_to. Throws type_error, missing_key, or std::out_of_range.
	template <class T> T from_json(const Value& value);

	// Update data from the fields or elements that are present. Omitted ones stay.
	// A new key, a new vector element, $replace, or a changed variant alternative is read with from_json.
	template <class T> void override_from_json(T& data, const Value& value);

	namespace detail
	{

		template <class T, class Tuple, std::size_t... I>
		Value schema_from_array(const Tuple& fields, std::index_sequence<I...> indices);

		inline Value without_key(const Value& value, const char* key);

		inline bool requests_replace(const Value& value);

		template <class T> bool take_object_replace(T& data, const Value& value);

		template <class T> bool take_array_replace(T& data, const Value& value);

		// Greater than zero while schema::optional_of<T>() is building. schema::required then omits the name.
		inline thread_local int optional_schema_depth = 0;

	} // namespace detail

	namespace schema
	{

		// Draft 2020-12 schema of a registered type, or of a Converter<T> that defines schema().
		// Only the outermost call sets $schema. Call of<U>() from inside Converter<T>::schema() for another type.
		template <class T> Value of();

		// Same document as of<T>(). Every object property is left out of required, including nested objects and $defs.
		// Variant tag and key names stay required. Field types and tuple minItems stay the same.
		// Only the outermost call sets $schema.
		template <class T> Value optional_of();

	} // namespace schema

	// ============================================================
	// Value
	// ============================================================

	class Value
	{
		std::shared_ptr<Doc> doc_;
		yyjson_mut_val* root_ = nullptr;

		Value(std::shared_ptr<Doc> doc, yyjson_mut_val* root) : doc_(std::move(doc)), root_(root)
		{
			if (!doc_ || (root_ == nullptr)) throw error("Invalid JSON value");
		}

		static void require(bool condition, const char* message)
		{
			if (!condition) throw error(message);
		}

		[[nodiscard]] yyjson_mut_val* clone_into(const Value& child) const
		{
			auto* copy = yyjson_mut_val_mut_copy(doc_->ptr, child.root_);

			if (copy == nullptr) throw std::bad_alloc();

			return copy;
		}

		template <class Fn> void for_each_member(const Fn& fn) const
		{
			std::size_t idx = 0;
			std::size_t max = 0;
			yyjson_mut_val* key = nullptr;
			yyjson_mut_val* item = nullptr;
			yyjson_mut_obj_foreach(root_, idx, max, key, item) { fn(Value(doc_, key), Value(doc_, item)); }
		}

		friend struct Converter<Value>;

		template <class T, class Enable> friend struct Converter;

		template <class T> friend T from_json(const Value& value);

		template <class T> friend Value schema::of();

		template <class T, class Tuple, std::size_t... I>
		friend Value detail::schema_from_array(const Tuple& fields, std::index_sequence<I...> indices);

		friend Value detail::without_key(const Value& value, const char* key);

	public:
		Value(const Value&) = default;
		Value(Value&&) noexcept = default;
		Value& operator=(const Value&) = default;
		Value& operator=(Value&&) noexcept = default;

		// JSON null. Value() and Value::null() are the same.
		Value() : doc_(std::make_shared<Doc>()), root_(yyjson_mut_null(doc_->ptr))
		{
			if (root_ == nullptr) throw std::bad_alloc();

			yyjson_mut_doc_set_root(doc_->ptr, root_);
		}

		// JSON null. Value() and Value::null() are the same.
		static Value null() { return Value(); }

		// Empty JSON object. jw::object() calls this.
		static Value object()
		{
			auto doc = std::make_shared<Doc>();
			auto* root = yyjson_mut_obj(doc->ptr);

			if (root == nullptr) throw std::bad_alloc();

			yyjson_mut_doc_set_root(doc->ptr, root);
			return Value(std::move(doc), root);
		}

		// Empty JSON array. jw::array() calls this.
		static Value array()
		{
			auto doc = std::make_shared<Doc>();
			auto* root = yyjson_mut_arr(doc->ptr);

			if (root == nullptr) throw std::bad_alloc();

			yyjson_mut_doc_set_root(doc->ptr, root);
			return Value(std::move(doc), root);
		}

		// Parse text into a Value. flags defaults to e_read_flag::none.
		// Use allow_comments, allow_trailing_commas, or allow_comments_and_trailing_commas. Throws parse_error.
		static Value parse(const std::string& text, e_read_flag flags = e_read_flag::none)
		{
			yyjson_read_err err{};

			yyjson_doc* parsed = yyjson_read_opts(
				const_cast<char*>(text.data()), text.size(), static_cast<yyjson_read_flag>(flags), nullptr, &err);

			if (parsed == nullptr)
			{
				throw parse_error(std::string("JSON parse error: ") + (err.msg != nullptr ? err.msg : "unknown error"));
			}

			yyjson_mut_doc* mutable_doc = yyjson_doc_mut_copy(parsed, nullptr);

			yyjson_doc_free(parsed);

			if (mutable_doc == nullptr) throw std::bad_alloc();

			std::shared_ptr<Doc> doc;

			try
			{
				doc = std::make_shared<Doc>(mutable_doc);
			}
			catch (...)
			{
				yyjson_mut_doc_free(mutable_doc);
				throw;
			}

			auto* root = yyjson_mut_doc_get_root(doc->ptr);

			if (root == nullptr) throw parse_error("Parsed JSON has no root");

			return Value(std::move(doc), root);
		}

		// True when this value is JSON null.
		bool is_null() const { return yyjson_mut_is_null(root_); }

		// True when this value is a JSON object.
		bool is_object() const { return yyjson_mut_is_obj(root_); }

		// True when this value is a JSON array.
		bool is_array() const { return yyjson_mut_is_arr(root_); }

		// True when this value is a JSON string.
		bool is_string() const { return yyjson_mut_is_str(root_); }

		// True when this value is a JSON number, integer or floating point.
		bool is_number() const { return yyjson_mut_is_num(root_); }

		// True when this value is a JSON boolean.
		bool is_bool() const { return yyjson_mut_is_bool(root_); }

		// Member count of an object, element count of an array, otherwise 0.
		std::size_t size() const
		{
			if (is_object()) return yyjson_mut_obj_size(root_);

			if (is_array()) return yyjson_mut_arr_size(root_);

			return 0;
		}

		// True when this object contains key. False for a missing key or when this value is not an object.
		bool has_key(const std::string& key) const
		{
			if (!is_object()) return false;

			return yyjson_mut_obj_get(root_, key.c_str()) != nullptr;
		}

		// Object member. Throws jw::error when this value is not an object, and missing_key when key is absent.
		Value operator[](const std::string& key) const
		{
			require(is_object(), "operator[] requires a JSON object");

			auto* item = yyjson_mut_obj_get(root_, key.c_str());

			if (item == nullptr) throw missing_key("Missing JSON key: " + key);

			return Value(doc_, item);
		}

		// Array element. Throws jw::error when this value is not an array, and std::out_of_range when index is past the end.
		Value operator[](std::size_t index) const
		{
			require(is_array(), "operator[] requires a JSON array");

			auto* item = yyjson_mut_arr_get(root_, index);

			if (item == nullptr) throw std::out_of_range("JSON array index out of range");

			return Value(doc_, item);
		}

		// Insert or replace key. An empty std::optional removes the key. Returns *this so calls can chain.
		template <class T> Value& set(const std::string& key, const T& value)
		{
			require(is_object(), "set() requires a JSON object");

			if constexpr (is_optional_v<T>)
			{
				if (!value.has_value())
				{
					if (yyjson_mut_obj_get(root_, key.c_str())) yyjson_mut_obj_remove_key(root_, key.c_str());
					return *this;
				}

				return set(key, *value);
			}

			Value child = to_value(value);

			if (yyjson_mut_obj_get(root_, key.c_str())) yyjson_mut_obj_remove_key(root_, key.c_str());

			auto* key_value = yyjson_mut_strncpy(doc_->ptr, key.data(), key.size());

			if (!key_value) throw std::bad_alloc();

			auto* child_value = clone_into(child);

			if (!yyjson_mut_obj_add(root_, key_value, child_value)) throw error("Failed to add JSON object member");

			return *this;
		}

		// String literal overload. A null const char* writes JSON null.
		Value& set(const std::string& key, const char* value)
		{
			if (value == nullptr) return set(key, nullptr);

			return set(key, std::string(value));
		}

		// Append an element. Returns *this so calls can chain. Throws jw::error when this value is not an array.
		template <class T> Value& push(const T& value)
		{
			require(is_array(), "push() requires a JSON array");

			Value child = to_value(value);
			auto* child_value = clone_into(child);

			if (!yyjson_mut_arr_append(root_, child_value)) throw error("Failed to append JSON array item");

			return *this;
		}

		// Read array element index as T. Throws std::out_of_range when index is past the end, and jw::error when this value is not an array.
		template <class T> T at(std::size_t index) const
		{
			require(is_array(), "at() requires a JSON array");

			auto* item = yyjson_mut_arr_get(root_, index);

			if (!item) throw std::out_of_range("JSON array index out of range");

			Value view(doc_, item);
			return from_json<T>(view);
		}

		// Read object member key as T. std::optional<U> is nullopt when the key is missing or the value is null.
		// A missing key for any other T throws missing_key. A present value of the wrong type throws.
		template <class T> T get(const std::string& key) const
		{
			require(is_object(), "get(key) requires a JSON object");

			auto* item = yyjson_mut_obj_get(root_, key.c_str());

			if (!item)
			{
				if constexpr (is_optional_v<T>) return std::nullopt;
				else throw missing_key("Missing JSON key: " + key);
			}

			Value view(doc_, item);
			return from_json<T>(view);
		}

		// nullopt only when key is missing. A present null or a wrong type still throws.
		template <class T> std::optional<T> try_get(const std::string& key) const
		{
			require(is_object(), "try_get(key) requires a JSON object");

			auto* item = yyjson_mut_obj_get(root_, key.c_str());

			if (!item) return std::nullopt;

			Value view(doc_, item);
			return from_json<T>(view);
		}

		// Decode this value as T. Same as jw::from_json<T>(value).
		template <class T> T get() const { return from_json<T>(*this); }

		// Copy a JSON array into a C array of length N. Throws type_error when the length differs.
		template <class T, std::size_t N> void read_to(T (&destination)[N]) const
		{
			if (!is_array() || size() != N) throw type_error("Expected JSON array of the requested length");

			for (std::size_t i = 0; i < N; ++i) destination[i] = at<T>(i);
		}

		// Underlying yyjson_mut_val*. Do not free it.
		[[nodiscard]] yyjson_mut_val* mut_val() const noexcept { return root_; }

		// Underlying yyjson_mut_doc* owned by this value. Do not free it.
		[[nodiscard]] yyjson_mut_doc* mut_doc() const noexcept { return doc_ ? doc_->ptr : nullptr; }

		// Serialize with e_write_flag: compact, pretty (4 spaces), or pretty_two_spaces.
		[[nodiscard]] std::string dump(e_write_flag flags) const
		{
			size_t length = 0;

			char* output = yyjson_mut_val_write(root_, static_cast<yyjson_write_flag>(flags), &length);

			if (output == nullptr) throw error("JSON serialization failed");

			try
			{
				std::string result(output, length);
				std::free(output);
				return result;
			}
			catch (...)
			{
				std::free(output);
				throw;
			}
		}

		// Serialize this value. pretty == false is compact; true is 4-space pretty print.
		[[nodiscard]] std::string dump(bool pretty = false) const
		{
			return dump(pretty ? e_write_flag::pretty : e_write_flag::compact);
		}
	};

	// ============================================================
	// Converter declarations and built-in conversions
	// ============================================================

	// Specialize in namespace jw for a type the macros do not cover.
	// encode builds JSON, decode reads it, override_decode applies a partial update, and schema() feeds schema::of<T>().
	template <class T, class Enable> struct Converter
	{
		static_assert(!std::is_same_v<T, T>,
			"No jw::Converter available for this type. "
			"Use JW_JSON_OBJECT, JW_JSON_OBJECT_DERIVED, JW_JSON_ARRAY, JW_JSON_ARRAY_DERIVED, JW_JSON_ENUM, "
			"JW_JSON_VARIANT_TAG, JW_JSON_VARIANT_KEY, or define a Converter specialization.");
	};

	namespace detail
	{

		template <class T> Value schema_of();

		template <class T> void set_schema_title(Value& schema);

		template <class T, class Tuple, std::size_t... I>
		Value schema_from_struct(const Tuple& fields, std::index_sequence<I...> /* indices */);

		// One past the last field that is not std::optional. Zero when every field is optional.
		template <class T, class Tuple, std::size_t... I>
		constexpr std::size_t array_min_length(std::index_sequence<I...> /* indices */)
		{
			if constexpr (sizeof...(I) == 0) return 0;

			constexpr std::array<bool, sizeof...(I)> optional_field{
				is_optional_v<std::remove_cv_t<std::remove_reference_t<
					decltype(std::declval<T>().*std::get<I>(std::declval<Tuple>()).second)>>>...};

			std::size_t minimum = 0;

			for (std::size_t index = 0; index < optional_field.size(); ++index)
			{
				if (!optional_field[index]) minimum = index + 1;
			}

			return minimum;
		}

		inline Value with_variant_tag(Value schema, const char* tag, const char* name);

		inline Value with_variant_key(Value payload, const char* name);

		template <class Variant, std::size_t I> void append_variant_schemas(Value& branches);

	} // namespace detail

	namespace schema
	{

		struct field
		{
			const char* name = nullptr;
			Value schema;
			bool required = true;
		};

		// {"type": "string"}
		inline Value string()
		{
			Value result = Value::object();
			result.set("type", "string");
			return result;
		}

		// {"type": "boolean"}
		inline Value boolean()
		{
			Value result = Value::object();
			result.set("type", "boolean");
			return result;
		}

		// {"type": "integer"}
		inline Value integer()
		{
			Value result = Value::object();
			result.set("type", "integer");
			return result;
		}

		// {"type": "number"}
		inline Value number()
		{
			Value result = Value::object();
			result.set("type", "number");
			return result;
		}

		// {"type": "null"}
		inline Value null()
		{
			Value result = Value::object();
			result.set("type", "null");
			return result;
		}

		// {} Accepts any JSON value.
		inline Value any() { return Value::object(); }

		// {"type":"array","items":items}. Pass min_length and max_length to add minItems and maxItems.
		inline Value array(const Value& items,
			std::optional<std::size_t> min_length = std::nullopt,
			std::optional<std::size_t> max_length = std::nullopt)
		{
			Value result = Value::object();
			result.set("type", "array");
			result.set("items", items);

			if (min_length.has_value()) result.set("minItems", *min_length);

			if (max_length.has_value()) result.set("maxItems", *max_length);

			return result;
		}

		// {"type":"object","additionalProperties":value_schema}
		inline Value map(const Value& value_schema)
		{
			Value result = Value::object();
			result.set("type", "object");
			result.set("additionalProperties", value_schema);
			return result;
		}

		// A property for schema::object. The name is listed in required.
		// During optional_of<T>(), the name is left out of required.
		inline field required(const char* name, Value schema)
		{
			return field{name, std::move(schema), detail::optional_schema_depth == 0};
		}

		// A property for schema::object. The name is left out of required.
		// It does not allow null; wrap the field schema in nullable for that.
		inline field optional(const char* name, Value schema) { return field{name, std::move(schema), false}; }

	} // namespace schema

	namespace detail
	{

		template <class Range> Value object_schema(const Range& fields)
		{
			Value properties = Value::object();
			Value required_names = Value::array();

			for (const auto& item : fields)
			{
				properties.set(item.name, item.schema);

				if (item.required) required_names.push(std::string(item.name));
			}

			Value result = Value::object();
			result.set("type", "object");
			result.set("properties", properties);

			if (required_names.size() != 0) result.set("required", required_names);

			return result;
		}

		template <class Range> Value string_enum(const Range& names)
		{
			Value result = schema::string();
			Value values = Value::array();

			for (const auto& name : names) values.push(std::string(name));

			result.set("enum", values);
			return result;
		}

		inline Value keyword_schema(const char* key, Value value)
		{
			Value result = Value::object();
			result.set(key, std::move(value));
			return result;
		}

	} // namespace detail

	namespace schema
	{

		// {"type":"object","properties":{...}}, plus required when any field is required.
		inline Value object(std::initializer_list<field> fields) { return detail::object_schema(fields); }

		// {"type":"string","enum":[names]}
		inline Value enumeration(std::initializer_list<const char*> names) { return detail::string_enum(names); }

		// {"anyOf":[...]}
		inline Value any_of(std::initializer_list<Value> branches)
		{
			Value options = Value::array();

			for (const Value& branch : branches) options.push(branch);

			return detail::keyword_schema("anyOf", std::move(options));
		}

		// {"oneOf":[...]}
		inline Value one_of(std::initializer_list<Value> branches)
		{
			Value options = Value::array();

			for (const Value& branch : branches) options.push(branch);

			return detail::keyword_schema("oneOf", std::move(options));
		}

		// {"allOf":[...]}
		inline Value all_of(std::initializer_list<Value> branches)
		{
			Value options = Value::array();

			for (const Value& branch : branches) options.push(branch);

			return detail::keyword_schema("allOf", std::move(options));
		}

		// anyOf of that schema and {"type":"null"}.
		inline Value nullable(const Value& schema) { return any_of({schema, null()}); }

		// {"$ref":"#/$defs/name"}. ~ and / in name are escaped.
		// origin prepends a document URI: ref("Node", "tree.json") is tree.json#/$defs/Node.
		inline Value ref(const char* name, const char* origin = nullptr)
		{
			std::string escaped;
			escaped.reserve(std::strlen(name));

			for (const char* cursor = name; *cursor != '\0'; ++cursor)
			{
				if (*cursor == '~') escaped += "~0";
				else if (*cursor == '/') escaped += "~1";
				else escaped += *cursor;
			}

			std::string pointer = "#/$defs/" + escaped;
			if (origin != nullptr && origin[0] != '\0') pointer.insert(0, origin);

			Value result = Value::object();
			result.set("$ref", pointer);
			return result;
		}

		// The schema plus $defs built from the name/schema pairs. An empty list returns schema unchanged.
		inline Value defs(Value schema, std::initializer_list<std::pair<const char*, Value>> definitions)
		{
			if (definitions.size() == 0) return schema;

			if (!schema.is_object()) throw type_error("JSON schema must be an object");

			Value body = Value::object();

			for (const auto& entry : definitions) body.set(entry.first, entry.second);

			schema.set("$defs", body);
			return schema;
		}

	} // namespace schema

	// Strings
	template <> struct Converter<std::string>
	{
		static Value encode(const std::string& value)
		{
			auto doc = std::make_shared<Doc>();

			auto* root = yyjson_mut_strncpy(doc->ptr, value.data(), value.size());

			if (root == nullptr) throw std::bad_alloc();

			yyjson_mut_doc_set_root(doc->ptr, root);
			return Value(std::move(doc), root);
		}

		static std::string decode(const Value& value)
		{
			if (!value.is_string()) throw type_error("Expected JSON string");

			return std::string(yyjson_mut_get_str(value.root_), yyjson_mut_get_len(value.root_));
		}

		static void override_decode(std::string& data, const Value& value) { data = decode(value); }

		static Value schema() { return schema::string(); }
	};

	// Filesystem paths. Native encoding and separators, from path.string().
	template <> struct Converter<std::filesystem::path>
	{
		static Value encode(const std::filesystem::path& value) { return Converter<std::string>::encode(value.string()); }

		static std::filesystem::path decode(const Value& value)
		{
			return std::filesystem::path(Converter<std::string>::decode(value));
		}

		static void override_decode(std::filesystem::path& data, const Value& value) { data = decode(value); }

		static Value schema() { return schema::string(); }
	};

	// C string pointers
	template <> struct Converter<const char*>
	{
		static Value encode(const char* value)
		{
			if (value == nullptr) return Value::null();

			return Converter<std::string>::encode(std::string(value));
		}

		static Value schema() { return schema::any_of({schema::string(), schema::null()}); }
	};

	// Booleans
	template <> struct Converter<bool>
	{
		static Value encode(bool value)
		{
			auto doc = std::make_shared<Doc>();
			auto* root = yyjson_mut_bool(doc->ptr, value);

			if (root == nullptr) throw std::bad_alloc();

			yyjson_mut_doc_set_root(doc->ptr, root);
			return Value(std::move(doc), root);
		}

		static bool decode(const Value& value)
		{
			if (!value.is_bool()) throw type_error("Expected JSON boolean");

			return yyjson_mut_get_bool(value.root_);
		}

		static void override_decode(bool& data, const Value& value) { data = decode(value); }

		static Value schema() { return schema::boolean(); }
	};

	// Integral types
	template <class T> struct Converter<T, std::enable_if_t<std::is_integral_v<T> && !std::is_same_v<T, bool>>>
	{

		static Value encode(T value)
		{
			auto doc = std::make_shared<Doc>();
			yyjson_mut_val* root = nullptr;

			if constexpr (std::is_signed_v<T>)
			{
				root = yyjson_mut_sint(doc->ptr, static_cast<int64_t>(value));
			}
			else
			{
				root = yyjson_mut_uint(doc->ptr, static_cast<uint64_t>(value));
			}

			if (root == nullptr) throw std::bad_alloc();

			yyjson_mut_doc_set_root(doc->ptr, root);
			return Value(std::move(doc), root);
		}

		static T decode(const Value& value)
		{
			if (!value.is_number() || !yyjson_mut_is_int(value.root_))
			{
				throw type_error("Expected JSON integer");
			}

			// Positive integers are stored as uint64, including values above
			// int64 max. Negatives are stored as int64.
			if (yyjson_mut_is_sint(value.root_))
			{
				const int64_t n = yyjson_mut_get_sint(value.root_);

				if constexpr (std::is_signed_v<T>)
				{
					if (n < static_cast<int64_t>(std::numeric_limits<T>::lowest())
						|| n > static_cast<int64_t>(std::numeric_limits<T>::max()))
					{
						throw std::out_of_range("JSON integer out of range");
					}

					return static_cast<T>(n);
				}

				if (n < 0)
				{
					throw std::out_of_range("JSON unsigned integer out of range");
				}

				const auto positive = static_cast<uint64_t>(n);
				if (positive > static_cast<uint64_t>(std::numeric_limits<T>::max()))
				{
					throw std::out_of_range("JSON unsigned integer out of range");
				}

				return static_cast<T>(positive);
			}

			const uint64_t n = yyjson_mut_get_uint(value.root_);

			if constexpr (std::is_signed_v<T>)
			{
				if (n > static_cast<uint64_t>(std::numeric_limits<T>::max()))
				{
					throw std::out_of_range("JSON integer out of range");
				}

				return static_cast<T>(n);
			}

			if (n > static_cast<uint64_t>(std::numeric_limits<T>::max()))
			{
				throw std::out_of_range("JSON unsigned integer out of range");
			}

			return static_cast<T>(n);
		}

		static void override_decode(T& data, const Value& value) { data = decode(value); }

		static Value schema() { return schema::integer(); }
	};

	// Floating-point types
	template <class T> struct Converter<T, std::enable_if_t<std::is_floating_point_v<T>>>
	{

		static Value encode(T value)
		{
			if (!std::isfinite(value)) throw error("JSON cannot represent NaN or infinity");

			auto doc = std::make_shared<Doc>();
			auto* root = yyjson_mut_real(doc->ptr, static_cast<double>(value));

			if (root == nullptr) throw std::bad_alloc();

			yyjson_mut_doc_set_root(doc->ptr, root);
			return Value(std::move(doc), root);
		}

		static T decode(const Value& value)
		{
			if (!value.is_number()) throw type_error("Expected JSON number");

			const double n = yyjson_mut_get_num(value.root_);

			if (!std::isfinite(n) || n < -static_cast<double>(std::numeric_limits<T>::max())
				|| n > static_cast<double>(std::numeric_limits<T>::max()))
			{
				throw std::out_of_range("JSON floating-point value out of range");
			}

			return static_cast<T>(n);
		}

		static void override_decode(T& data, const Value& value) { data = decode(value); }

		static Value schema() { return schema::number(); }
	};

	// Null pointer -> JSON null
	template <> struct Converter<std::nullptr_t>
	{
		static Value encode(std::nullptr_t) { return Value::null(); }

		static std::nullptr_t decode(const Value& value)
		{
			if (!value.is_null()) throw type_error("Expected JSON null");

			return nullptr;
		}

		static void override_decode(std::nullptr_t& data, const Value& value) { data = decode(value); }

		static Value schema() { return schema::null(); }
	};

	// Value itself
	template <> struct Converter<Value>
	{
		static Value encode(const Value& value) { return value; }

		static Value decode(const Value& value) { return value; }

		static void override_decode(Value& data, const Value& value) { data = decode(value); }

		// Any JSON instance.
		static Value schema() { return schema::any(); }
	};

	// Vectors
	template <class T> struct Converter<std::vector<T>>
	{
		static Value encode(const std::vector<T>& items)
		{
			Value result = Value::array();

			for (const auto& item : items) result.push(item);

			return result;
		}

		static std::vector<T> decode(const Value& value)
		{
			if (!value.is_array()) throw type_error("Expected JSON array");

			std::vector<T> result;
			result.reserve(value.size());

			for (std::size_t i = 0; i < value.size(); ++i) result.push_back(value.at<T>(i));

			return result;
		}

		// Null removes the element at that original index. A null past the original
		// end is ignored. Indexes refer to positions from before those removals.
		static void override_decode(std::vector<T>& data, const Value& value)
		{
			if (detail::take_array_replace(data, value)) return;

			if (!value.is_array()) throw type_error("Expected JSON array");

			const std::size_t original = data.size();
			std::vector<std::size_t> erase_at;

			for (std::size_t index = 0; index < value.size(); ++index)
			{
				const Value item = value[index];

				if (item.is_null())
				{
					if (index < original) erase_at.push_back(index);
					continue;
				}

				if (index < original)
				{
					if constexpr (std::is_same_v<T, bool>)
					{
						const bool decoded = from_json<bool>(item);
						data[index] = decoded;
					}
					else
					{
						override_from_json(data[index], item);
					}
				}
				else
				{
					data.push_back(from_json<T>(item));
				}
			}

			for (std::size_t index = erase_at.size(); index > 0; --index)
			{
				data.erase(data.begin() + static_cast<std::ptrdiff_t>(erase_at[index - 1]));
			}
		}

		static Value schema() { return schema::array(detail::schema_of<T>()); }
	};

	// Sets. Encoded as a JSON array. A present array replaces the set.
	template <class T, class Compare, class Alloc> struct Converter<std::set<T, Compare, Alloc>>
	{
		static Value encode(const std::set<T, Compare, Alloc>& items)
		{
			Value result = Value::array();

			for (const auto& item : items) result.push(item);

			return result;
		}

		static std::set<T, Compare, Alloc> decode(const Value& value)
		{
			if (!value.is_array()) throw type_error("Expected JSON array");

			std::set<T, Compare, Alloc> result;

			for (std::size_t i = 0; i < value.size(); ++i) result.insert(value.at<T>(i));

			return result;
		}

		static void override_decode(std::set<T, Compare, Alloc>& data, const Value& value)
		{
			if (detail::take_array_replace(data, value)) return;

			data = decode(value);
		}

		static Value schema()
		{
			Value result = schema::array(detail::schema_of<T>());
			result.set("uniqueItems", true);
			return result;
		}
	};

	// Optional values. Empty encodes as JSON null.
	// Object fields omit an empty optional through Value::set.
	template <class T> struct Converter<std::optional<T>>
	{
		static Value encode(const std::optional<T>& value)
		{
			if (!value.has_value()) return Value::null();

			return to_value(*value);
		}

		static std::optional<T> decode(const Value& value)
		{
			if (value.is_null()) return std::nullopt;

			return from_json<T>(value);
		}

		static void override_decode(std::optional<T>& data, const Value& value)
		{
			if (value.is_null())
			{
				data = std::nullopt;
				return;
			}

			if (!data.has_value())
			{
				data = from_json<T>(value);
				return;
			}

			override_from_json(*data, value);
		}

		static Value schema() { return schema::nullable(detail::schema_of<T>()); }
	};

	namespace detail
	{

		template <class K> std::string object_key(const K& key)
		{
			Value encoded = to_value(key);

			if (!encoded.is_string()) throw type_error("JSON object key must be a string");

			return from_json<std::string>(encoded);
		}

	} // namespace detail

	template <class K, class V> struct Converter<std::map<K, V>>
	{
		static Value encode(const std::map<K, V>& items)
		{
			Value result = Value::object();

			for (const auto& [key, item] : items) result.set(detail::object_key(key), item);

			return result;
		}

		static std::map<K, V> decode(const Value& value)
		{
			if (!value.is_object()) throw type_error("Expected JSON object");

			std::map<K, V> result;
			value.for_each_member([&](Value key, Value item) { result.emplace(from_json<K>(key), from_json<V>(item)); });
			return result;
		}

		static void override_decode(std::map<K, V>& data, const Value& value)
		{
			if (!value.is_object()) throw type_error("Expected JSON object");

			if (detail::take_object_replace(data, value)) return;

			value.for_each_member([&](Value key, Value item) {
				K decoded = from_json<K>(key);

				if (item.is_null())
				{
					data.erase(decoded);
					return;
				}

				auto found = data.find(decoded);

				if (found == data.end()) data.emplace(std::move(decoded), from_json<V>(item));
				else override_from_json(found->second, item);
			});
		}

		static Value schema() { return schema::map(detail::schema_of<V>()); }
	};

	template <class K, class V> struct Converter<std::vector<std::pair<K, V>>>
	{
		static Value encode(const std::vector<std::pair<K, V>>& items)
		{
			Value result = Value::object();

			for (const auto& [key, item] : items) result.set(detail::object_key(key), item);

			return result;
		}

		static std::vector<std::pair<K, V>> decode(const Value& value)
		{
			if (!value.is_object()) throw type_error("Expected JSON object");

			std::vector<std::pair<K, V>> result;
			result.reserve(value.size());
			value.for_each_member([&](Value key, Value item) { result.emplace_back(from_json<K>(key), from_json<V>(item)); });
			return result;
		}

		static void override_decode(std::vector<std::pair<K, V>>& data, const Value& value)
		{
			if (!value.is_object()) throw type_error("Expected JSON object");

			if (detail::take_object_replace(data, value)) return;

			value.for_each_member([&](Value key, Value item) {
				K decoded = from_json<K>(key);
				auto found = data.begin();

				for (; found != data.end(); ++found)
				{
					if (found->first == decoded) break;
				}

				if (item.is_null())
				{
					if (found != data.end()) data.erase(found);
					return;
				}

				if (found == data.end()) data.emplace_back(std::move(decoded), from_json<V>(item));
				else override_from_json(found->second, item);
			});
		}

		static Value schema() { return schema::map(detail::schema_of<V>()); }
	};

	template <class T, std::size_t N> struct Converter<std::array<T, N>>
	{
		static Value encode(const std::array<T, N>& items)
		{
			Value result = Value::array();

			for (const auto& item : items) result.push(item);

			return result;
		}

		static std::array<T, N> decode(const Value& value)
		{
			if (!value.is_array() || value.size() != N) throw type_error("Expected JSON array of the requested length");

			std::array<T, N> result{};

			for (std::size_t i = 0; i < N; ++i) result[i] = value.at<T>(i);

			return result;
		}

		static void override_decode(std::array<T, N>& data, const Value& value)
		{
			if (detail::take_array_replace(data, value)) return;

			if (!value.is_array()) throw type_error("Expected JSON array");

			if (value.size() > N) throw type_error("Expected JSON array of the requested length");

			for (std::size_t index = 0; index < value.size(); ++index)
			{
				const Value item = value[index];

				if (item.is_null()) data[index] = from_json<T>(item);
				else override_from_json(data[index], item);
			}
		}

		static Value schema() { return schema::array(detail::schema_of<T>(), N, N); }
	};

	// C arrays can be encoded. Read them with Value::read_to.
	template <class T, std::size_t N> struct Converter<T[N]>
	{
		static Value encode(const T (&items)[N])
		{
			Value result = Value::array();

			for (std::size_t i = 0; i < N; ++i) result.push(items[i]);

			return result;
		}

		static Value schema() { return schema::array(detail::schema_of<T>(), N, N); }
	};

	// ============================================================
	// Generic conversion entry points
	// ============================================================

	// Encode a C++ value. Built-ins include string, filesystem path, bool, numbers, nullptr, optional, vector, set, array, C array, map, and vector of pairs.
	// Registered types and Converter<T> work too.
	template <class T> Value to_value(const T& value)
	{
		if constexpr (std::is_array_v<T>) return Converter<T>::encode(value);
		else return Converter<std::decay_t<T>>::encode(value);
	}

	// Decode value as T. Read a C array with read_to. Throws type_error, missing_key, or std::out_of_range.
	template <class T> T from_json(const Value& value) { return Converter<T>::decode(value); }

	namespace detail
	{

		inline Value without_key(const Value& value, const char* key)
		{
			Value result = Value::object();

			value.for_each_member([&](Value member_key, Value item) {
				const std::string name = from_json<std::string>(member_key);

				if (name != key) result.set(name, item);
			});

			return result;
		}

		inline bool requests_replace(const Value& value)
		{
			if (!value.is_object() || !value.has_key("$replace")) return false;

			const Value flag = value["$replace"];

			if (!flag.is_bool() || !flag.get<bool>()) throw type_error("$replace must be true");

			return true;
		}

		template <class T> bool take_object_replace(T& data, const Value& value)
		{
			if (!requests_replace(value)) return false;

			data = from_json<T>(without_key(value, "$replace"));
			return true;
		}

		template <class T> bool take_array_replace(T& data, const Value& value)
		{
			if (!value.is_object()) return false;

			if (!requests_replace(value)) throw type_error("Expected JSON array");

			if (!value.has_key("$value")) throw missing_key("Missing JSON key: $value");

			data = from_json<T>(value["$value"]);
			return true;
		}

		template <class T, class = void> struct converter_has_override_decode : std::false_type
		{
		};

		template <class T>
		struct converter_has_override_decode<T,
			std::void_t<decltype(Converter<T>::override_decode(std::declval<T&>(), std::declval<const Value&>()))>>
			: std::true_type
		{
		};

	} // namespace detail

	// Update data from the fields or elements that are present. Omitted ones stay.
	// A new key, a new vector element, $replace, or a changed variant alternative is read with from_json.
	template <class T> void override_from_json(T& data, const Value& value)
	{
		static_assert(detail::converter_has_override_decode<T>::value,
			"No jw::Converter<T>::override_decode. Custom converters must implement override_decode.");

		Converter<T>::override_decode(data, value);
	}

	// Empty JSON object. Same as Value::object(). Chain set() to add members.
	inline Value object() { return Value::object(); }

	// Empty JSON array. Same as Value::array(). Chain push() to append items.
	inline Value array() { return Value::array(); }

	// Parse text into a Value. flags defaults to e_read_flag::none.
	// Use allow_comments, allow_trailing_commas, or allow_comments_and_trailing_commas. Throws parse_error.
	inline Value parse(const std::string& text, e_read_flag flags = e_read_flag::none) { return Value::parse(text, flags); }

	// Serialize value. pretty == false is compact; true is 4-space pretty print. Same as value.dump(pretty).
	inline std::string stringify(const Value& value, bool pretty = false) { return value.dump(pretty); }

	// Serialize with e_write_flag: compact, pretty (4 spaces), or pretty_two_spaces.
	inline std::string stringify(const Value& value, e_write_flag flags) { return value.dump(flags); }

	// ============================================================
	// Struct field registration
	// ============================================================

	template <class T, class = void> struct has_struct_traits : std::false_type
	{
	};

	template <class T> struct has_struct_traits<T, std::void_t<decltype(StructTraits<T>::fields())>> : std::true_type
	{
	};

	template <class T, class = void> struct has_array_traits : std::false_type
	{
	};

	template <class T> struct has_array_traits<T, std::void_t<decltype(ArrayTraits<T>::fields())>> : std::true_type
	{
	};

	template <class T, class = void> struct has_enum_traits : std::false_type
	{
	};

	template <class T> struct has_enum_traits<T, std::void_t<decltype(EnumTraits<T>::entries())>> : std::true_type
	{
	};

	template <class T, class = void> struct has_variant_traits : std::false_type
	{
	};

	template <class T> struct has_variant_traits<T, std::void_t<decltype(VariantTraits<T>::names())>> : std::true_type
	{
	};

	template <class T, class = void> struct variant_has_tag : std::false_type
	{
	};

	template <class T> struct variant_has_tag<T, std::void_t<decltype(VariantTraits<T>::tag())>> : std::true_type
	{
	};

	// Encode a registered struct.
	template <class T, class Tuple, std::size_t... I>
	Value encode_struct_fields(const T& object, const Tuple& fields, std::index_sequence<I...> /* indices */)
	{

		Value result = Value::object();

		(result.set(std::get<I>(fields).first, object.*(std::get<I>(fields).second)), ...);

		return result;
	}

	// Decode a registered struct.
	template <class T, class Tuple, std::size_t... I>
	T decode_struct_fields(const Value& value, const Tuple& fields, std::index_sequence<I...> /* indices */)
	{

		T result{};

		((result.*(std::get<I>(fields).second)
			 = value.get<std::remove_cv_t<std::remove_reference_t<decltype(result.*(std::get<I>(fields).second))>>>(
				 std::get<I>(fields).first)),
			...);

		return result;
	}

	// Update only the registered fields that are present.
	template <class T, class Tuple, std::size_t... I>
	void override_struct_fields(T& result, const Value& value, const Tuple& fields, std::index_sequence<I...> /* indices */)
	{
		if (!value.is_object()) throw type_error("Expected JSON object for registered struct");

		if (detail::take_object_replace(result, value)) return;

		(([&] {
			if (!value.has_key(std::get<I>(fields).first)) return;

			override_from_json(result.*(std::get<I>(fields).second), value[std::get<I>(fields).first]);
		}()),
			...);
	}

	// Registered struct converter.
	template <class T> struct Converter<T, std::enable_if_t<has_struct_traits<T>::value>>
	{

		static Value encode(const T& object)
		{
			constexpr std::size_t count = std::tuple_size_v<decltype(StructTraits<T>::fields())>;

			return encode_struct_fields(object, StructTraits<T>::fields(), std::make_index_sequence<count>{});
		}

		static T decode(const Value& value)
		{
			if (!value.is_object()) throw type_error("Expected JSON object for registered struct");

			constexpr std::size_t count = std::tuple_size_v<decltype(StructTraits<T>::fields())>;

			return decode_struct_fields<T>(value, StructTraits<T>::fields(), std::make_index_sequence<count>{});
		}

		static void override_decode(T& data, const Value& value)
		{
			constexpr std::size_t count = std::tuple_size_v<decltype(StructTraits<T>::fields())>;

			override_struct_fields(data, value, StructTraits<T>::fields(), std::make_index_sequence<count>{});
		}

		static Value schema()
		{
			constexpr std::size_t count = std::tuple_size_v<decltype(StructTraits<T>::fields())>;

			return detail::schema_from_struct<T>(StructTraits<T>::fields(), std::make_index_sequence<count>{});
		}
	};

	// Encode a registered tuple. Trailing empty optionals are omitted.
	// An empty optional before a later present field stays as JSON null.
	template <class T, class Tuple, std::size_t... I>
	Value encode_array_fields(const T& object, const Tuple& fields, std::index_sequence<I...> /* indices */)
	{
		constexpr std::size_t count = sizeof...(I);
		std::size_t end = count;

		(([&] {
			constexpr std::size_t index = count - 1 - I;
			using Field = std::remove_cv_t<
				std::remove_reference_t<decltype(object.*(std::get<index>(fields).second))>>;

			if constexpr (is_optional_v<Field>)
			{
				if (end == index + 1 && !(object.*(std::get<index>(fields).second)).has_value()) end = index;
			}
		}()),
			...);

		Value result = Value::array();
		std::size_t index = 0;

		(([&] {
			if (index < end) result.push(object.*(std::get<I>(fields).second));

			++index;
		}()),
			...);

		return result;
	}

	// Decode a registered tuple. Missing tail slots stay value-initialized.
	template <class T, class Tuple, std::size_t... I>
	T decode_array_fields(const Value& value, const Tuple& fields, std::index_sequence<I...> indices)
	{
		constexpr std::size_t count = sizeof...(I);
		constexpr std::size_t minimum = detail::array_min_length<T, Tuple>(indices);

		if (value.size() < minimum || value.size() > count)
		{
			throw type_error("JSON array length is outside the registered range");
		}

		T result{};
		std::size_t index = 0;

		(([&] {
			using Field = std::remove_cv_t<
				std::remove_reference_t<decltype(result.*(std::get<I>(fields).second))>>;

			if (index < value.size()) result.*(std::get<I>(fields).second) = value.at<Field>(index);

			++index;
		}()),
			...);

		return result;
	}

	// Update provided positions. A shorter patch keeps the tail. Null is decoded with from_json.
	template <class T, class Tuple, std::size_t... I>
	void override_array_fields(T& result, const Value& value, const Tuple& fields, std::index_sequence<I...> /* indices */)
	{
		if (detail::take_array_replace(result, value)) return;

		if (!value.is_array()) throw type_error("Expected JSON array for registered tuple");

		constexpr std::size_t count = sizeof...(I);

		if (value.size() > count) throw type_error("JSON array length is outside the registered range");

		std::size_t index = 0;

		(([&] {
			using Field = std::remove_cv_t<
				std::remove_reference_t<decltype(result.*(std::get<I>(fields).second))>>;

			if (index < value.size())
			{
				const Value item = value[index];

				if (item.is_null()) result.*(std::get<I>(fields).second) = from_json<Field>(item);
				else override_from_json(result.*(std::get<I>(fields).second), item);
			}

			++index;
		}()),
			...);
	}

	// Registered tuple converter.
	template <class T> struct Converter<T, std::enable_if_t<has_array_traits<T>::value>>
	{

		static Value encode(const T& object)
		{
			constexpr std::size_t count = std::tuple_size_v<decltype(ArrayTraits<T>::fields())>;

			return encode_array_fields(object, ArrayTraits<T>::fields(), std::make_index_sequence<count>{});
		}

		static T decode(const Value& value)
		{
			if (!value.is_array()) throw type_error("Expected JSON array for registered tuple");

			constexpr std::size_t count = std::tuple_size_v<decltype(ArrayTraits<T>::fields())>;

			return decode_array_fields<T>(value, ArrayTraits<T>::fields(), std::make_index_sequence<count>{});
		}

		static void override_decode(T& data, const Value& value)
		{
			constexpr std::size_t count = std::tuple_size_v<decltype(ArrayTraits<T>::fields())>;

			override_array_fields(data, value, ArrayTraits<T>::fields(), std::make_index_sequence<count>{});
		}

		static Value schema()
		{
			constexpr std::size_t count = std::tuple_size_v<decltype(ArrayTraits<T>::fields())>;

			return detail::schema_from_array<T>(ArrayTraits<T>::fields(), std::make_index_sequence<count>{});
		}
	};

	// Registered enum converter. A known name is a JSON string. Any JSON integer is the
	// underlying value, including one that is not a registered enumerator.
	template <class T> struct Converter<T, std::enable_if_t<has_enum_traits<T>::value>>
	{

		static Value encode(T value)
		{
			for (const auto& entry : EnumTraits<T>::entries())
			{
				if (entry.first == value) return Converter<std::string>::encode(entry.second);
			}

			using Underlying = std::underlying_type_t<T>;
			return Converter<Underlying>::encode(static_cast<Underlying>(value));
		}

		static T decode(const Value& value)
		{
			if (value.is_string())
			{
				const std::string text = Converter<std::string>::decode(value);

				for (const auto& entry : EnumTraits<T>::entries())
				{
					if (text == entry.second) return entry.first;
				}

				throw type_error("Unknown enum name");
			}

			using Underlying = std::underlying_type_t<T>;
			return static_cast<T>(Converter<Underlying>::decode(value));
		}

		static void override_decode(T& data, const Value& value) { data = decode(value); }

		static Value schema()
		{
			std::vector<const char*> names;

			for (const auto& entry : EnumTraits<T>::entries()) names.push_back(entry.second);

			Value branches = Value::array();
			branches.push(detail::string_enum(names));
			branches.push(schema::integer());

			Value result = Value::object();
			detail::set_schema_title<T>(result);
			result.set("anyOf", branches);
			return result;
		}
	};

	namespace detail
	{

		// std::variant<Ts...> is a simple-template-id, so deduction also
		// accepts a type that publicly converts to exactly one such base.
		template <class... Ts> std::variant<Ts...> variant_base_of(const std::variant<Ts...>&);

		template <class T, class = void> struct is_variant_type : std::false_type
		{
		};

		template <class T>
		struct is_variant_type<T, std::void_t<decltype(variant_base_of(std::declval<const T&>()))>> : std::true_type
		{
			using type = decltype(variant_base_of(std::declval<const T&>()));
		};

		template <class T> using variant_base_t = typename is_variant_type<T>::type;

		template <class Names> constexpr bool variant_names_are_unique(const Names& names)
		{
			for (std::size_t i = 0; i < names.size(); ++i)
			{
				for (std::size_t j = i + 1; j < names.size(); ++j)
				{
					if (std::string_view(names[i]) == std::string_view(names[j])) return false;
				}
			}

			return true;
		}

		// Match a tag field value to an alternative, in registration order.
		template <class Variant, std::size_t I> Variant decode_variant_tag(const Value& value, const std::string& tag)
		{
			using Base = variant_base_t<Variant>;
			constexpr auto names = VariantTraits<Variant>::names();

			if constexpr (I >= std::variant_size_v<Base>)
			{
				throw type_error("Unknown variant tag");
			}
			else if (tag == names[I])
			{
				return Variant(std::in_place_index<I>, from_json<std::variant_alternative_t<I, Base>>(value));
			}
			else
			{
				return decode_variant_tag<Variant, I + 1>(value, tag);
			}
		}

		// Match the single object key to an alternative, in registration order.
		template <class Variant, std::size_t I> Variant decode_variant_key(const Value& value)
		{
			using Base = variant_base_t<Variant>;
			constexpr auto names = VariantTraits<Variant>::names();

			if constexpr (I >= std::variant_size_v<Base>)
			{
				throw type_error("Unknown variant key");
			}
			else if (value.has_key(names[I]))
			{
				return Variant(std::in_place_index<I>, from_json<std::variant_alternative_t<I, Base>>(value[names[I]]));
			}
			else
			{
				return decode_variant_key<Variant, I + 1>(value);
			}
		}

	} // namespace detail

	// Registered variant converter.
	// Tag mode reads a discriminator field and decodes the same object.
	// Key mode reads the value of the single object key.
	// T is std::variant<Ts...> or a class that publicly inherits it.
	template <class T>
	struct Converter<T, std::enable_if_t<has_variant_traits<T>::value && detail::is_variant_type<T>::value>>
	{
		using variant_type = detail::variant_base_t<T>;

		static constexpr auto alternative_names = VariantTraits<T>::names();

		static_assert(alternative_names.size() == std::variant_size_v<variant_type>,
			"JW_JSON_VARIANT name count must match the variant");
		static_assert(detail::variant_names_are_unique(alternative_names), "JW_JSON_VARIANT names must be unique");
		static_assert(std::is_constructible_v<T,
						  std::in_place_index_t<0>,
						  std::variant_alternative_t<0, variant_type>>,
			"Derived variant must inherit constructors with using variant::variant");

		static Value encode(const T& value)
		{
			if (value.valueless_by_exception()) throw type_error("Valueless variant");

			const variant_type& base = value;
			Value payload = std::visit([](const auto& alternative) { return to_value(alternative); }, base);

			if constexpr (variant_has_tag<T>::value)
			{
				if (!payload.is_object()) throw type_error("Tagged variant alternative must be a JSON object");

				payload.set(VariantTraits<T>::tag(), alternative_names[value.index()]);
				return payload;
			}

			Value result = Value::object();
			result.set(alternative_names[value.index()], payload);
			return result;
		}

		static T decode(const Value& value)
		{
			if (!value.is_object()) throw type_error("Expected JSON object for variant");

			if constexpr (variant_has_tag<T>::value)
			{
				const std::string tag = value.get<std::string>(VariantTraits<T>::tag());
				return detail::decode_variant_tag<T, 0>(value, tag);
			}

			if (value.size() != 1) throw type_error("Expected a single-key JSON object for variant");

			return detail::decode_variant_key<T, 0>(value);
		}

		static void override_decode(T& data, const Value& value)
		{
			if (!value.is_object()) throw type_error("Expected JSON object for variant");

			if (detail::take_object_replace(data, value)) return;

			if (data.valueless_by_exception())
			{
				data = from_json<T>(value);
				return;
			}

			if constexpr (variant_has_tag<T>::value)
			{
				const char* tag_name = VariantTraits<T>::tag();

				if (value.has_key(tag_name))
				{
					const std::string tag = value.get<std::string>(tag_name);

					if (tag != alternative_names[data.index()])
					{
						data = from_json<T>(value);
						return;
					}
				}

				variant_type& base = data;
				std::visit([&](auto& alternative) { override_from_json(alternative, value); }, base);
				return;
			}

			if (value.size() != 1) throw type_error("Expected a single-key JSON object for variant");

			std::string key_name;
			Value payload;
			value.for_each_member([&](Value key, Value item) {
				key_name = from_json<std::string>(key);
				payload = item;
			});

			if (key_name == alternative_names[data.index()])
			{
				variant_type& base = data;
				std::visit([&](auto& alternative) { override_from_json(alternative, payload); }, base);
				return;
			}

			data = from_json<T>(value);
		}

		static Value schema()
		{
			Value branches = Value::array();
			detail::append_variant_schemas<T, 0>(branches);

			Value body = detail::keyword_schema("oneOf", std::move(branches));
			Value result = Value::object();
			detail::set_schema_title<T>(result);
			result.set("oneOf", body["oneOf"]);
			return result;
		}
	};

	// ============================================================
	// JSON Schema (draft 2020-12)
	// ============================================================

	namespace detail
	{

		struct SchemaDef
		{
			const char* name = nullptr;
			Value body;
			void (*id)() = nullptr;
		};

		struct SchemaScope
		{
			static inline thread_local int depth = 0;
			static inline thread_local std::vector<SchemaDef>* defs = nullptr;

			std::vector<SchemaDef> local;
			bool outer;

			SchemaScope() : outer(depth++ == 0)
			{
				if (outer) defs = &local;
			}

			SchemaScope(const SchemaScope&) = delete;
			SchemaScope& operator=(const SchemaScope&) = delete;

			~SchemaScope()
			{
				if (outer) defs = nullptr;

				--depth;
			}
		};

		template <class T> struct schema_state
		{
			static inline thread_local int depth = 0;
			static inline thread_local bool used_ref = false;
		};

		template <class T> void schema_identity() {}

		template <class T, class = void> struct has_struct_type_name : std::false_type
		{
		};

		template <class T>
		struct has_struct_type_name<T, std::void_t<decltype(StructTraits<T>::type_name())>> : std::true_type
		{
		};

		template <class T, class = void> struct has_array_type_name : std::false_type
		{
		};

		template <class T>
		struct has_array_type_name<T, std::void_t<decltype(ArrayTraits<T>::type_name())>> : std::true_type
		{
		};

		template <class T, class = void> struct has_enum_type_name : std::false_type
		{
		};

		template <class T>
		struct has_enum_type_name<T, std::void_t<decltype(EnumTraits<T>::type_name())>> : std::true_type
		{
		};

		template <class T, class = void> struct has_variant_type_name : std::false_type
		{
		};

		template <class T>
		struct has_variant_type_name<T, std::void_t<decltype(VariantTraits<T>::type_name())>> : std::true_type
		{
		};

		template <class T, class = void> struct converter_has_schema : std::false_type
		{
		};

		template <class T>
		struct converter_has_schema<T, std::void_t<decltype(Converter<T>::schema())>> : std::true_type
		{
		};

		template <class T>
		inline constexpr bool is_schema_named_v = has_struct_traits<T>::value || has_array_traits<T>::value
			|| has_enum_traits<T>::value || has_variant_traits<T>::value;

		template <class T> void set_schema_title(Value& schema)
		{
			if constexpr (has_struct_traits<T>::value)
			{
				if constexpr (has_struct_type_name<T>::value) schema.set("title", StructTraits<T>::type_name());
			}
			else if constexpr (has_array_traits<T>::value)
			{
				if constexpr (has_array_type_name<T>::value) schema.set("title", ArrayTraits<T>::type_name());
			}
			else if constexpr (has_enum_traits<T>::value)
			{
				if constexpr (has_enum_type_name<T>::value) schema.set("title", EnumTraits<T>::type_name());
			}
			else if constexpr (has_variant_traits<T>::value)
			{
				if constexpr (has_variant_type_name<T>::value) schema.set("title", VariantTraits<T>::type_name());
			}
		}

		template <class T> const char* schema_type_name()
		{
			if constexpr (has_struct_traits<T>::value && has_struct_type_name<T>::value)
			{
				return StructTraits<T>::type_name();
			}
			else if constexpr (has_array_traits<T>::value && has_array_type_name<T>::value)
			{
				return ArrayTraits<T>::type_name();
			}
			else if constexpr (has_enum_traits<T>::value && has_enum_type_name<T>::value)
			{
				return EnumTraits<T>::type_name();
			}
			else if constexpr (has_variant_traits<T>::value && has_variant_type_name<T>::value)
			{
				return VariantTraits<T>::type_name();
			}
			else
			{
				return nullptr;
			}
		}

		template <class T> void note_schema_def(const char* name, const Value& body)
		{
			auto* defs = SchemaScope::defs;

			if (defs == nullptr) throw type_error("Schema definitions are unavailable");

			void (*id)() = &schema_identity<T>;

			for (const auto& def : *defs)
			{
				if (def.id == id) return;

				if (std::strcmp(def.name, name) == 0) throw type_error("Duplicate schema name");
			}

			defs->push_back(SchemaDef{name, Value::parse(body.dump()), id});
		}

		inline Value with_variant_tag(Value schema, const char* tag, const char* name)
		{
			if (!schema.is_object() || !schema.has_key("type") || schema.get<std::string>("type") != "object")
			{
				throw type_error("Tagged variant alternative must be a JSON object");
			}

			if (!schema.has_key("properties")) schema.set("properties", Value::object());

			Value constant = Value::object();
			constant.set("const", name);
			schema["properties"].set(tag, constant);

			if (!schema.has_key("required"))
			{
				Value required = Value::array();
				required.push(std::string(tag));
				schema.set("required", required);
				return schema;
			}

			Value required = schema["required"];

			for (std::size_t index = 0; index < required.size(); ++index)
			{
				if (required.at<std::string>(index) == tag) return schema;
			}

			required.push(std::string(tag));
			return schema;
		}

		inline Value with_variant_key(Value payload, const char* name)
		{
			Value result = Value::object();
			result.set("type", "object");

			Value properties = Value::object();
			properties.set(name, payload);
			result.set("properties", properties);

			Value required = Value::array();
			required.push(std::string(name));
			result.set("required", required);
			result.set("additionalProperties", false);
			return result;
		}

		template <class Variant, std::size_t I> void append_variant_schemas(Value& branches)
		{
			using Base = variant_base_t<Variant>;

			if constexpr (I < std::variant_size_v<Base>)
			{
				using Alternative = std::variant_alternative_t<I, Base>;
				constexpr auto names = VariantTraits<Variant>::names();
				Value alternative = schema_of<Alternative>();

				if constexpr (variant_has_tag<Variant>::value)
				{
					branches.push(with_variant_tag(std::move(alternative), VariantTraits<Variant>::tag(), names[I]));
				}
				else
				{
					branches.push(with_variant_key(std::move(alternative), names[I]));
				}

				append_variant_schemas<Variant, I + 1>(branches);
			}
		}

		template <class T, class Tuple, std::size_t... I>
		Value schema_from_struct(const Tuple& fields, std::index_sequence<I...> /* indices */)
		{
			std::vector<schema::field> items;

			auto add = [&](const char* name, auto member) {
				using Field = std::remove_cv_t<std::remove_reference_t<decltype(std::declval<T>().*member)>>;
				Value child = schema_of<Field>();

				if constexpr (is_optional_v<Field>) items.push_back(schema::optional(name, std::move(child)));
				else items.push_back(schema::required(name, std::move(child)));
			};

			(add(std::get<I>(fields).first, std::get<I>(fields).second), ...);

			Value body = object_schema(items);
			Value result = Value::object();
			set_schema_title<T>(result);
			result.set("type", body.get<std::string>("type"));
			result.set("properties", body["properties"]);

			if (body.has_key("required")) result.set("required", body["required"]);

			return result;
		}

		template <class T, class Tuple, std::size_t... I>
		Value schema_from_array(const Tuple& fields, std::index_sequence<I...> indices)
		{
			Value prefix = Value::array();

			auto add = [&](const char* name, auto member) {
				using Field = std::remove_cv_t<std::remove_reference_t<decltype(std::declval<T>().*member)>>;
				Value child = schema_of<Field>();
				Value described = Value::object();
				described.set("description", name);

				child.for_each_member([&](Value key, Value item) {
					const std::string key_text = from_json<std::string>(key);

					if (key_text != "description") described.set(key_text, item);
				});

				prefix.push(std::move(described));
			};

			(add(std::get<I>(fields).first, std::get<I>(fields).second), ...);

			Value result = Value::object();
			set_schema_title<T>(result);
			result.set("type", "array");
			result.set("prefixItems", prefix);
			result.set("items", false);
			result.set("minItems", array_min_length<T, Tuple>(indices));
			result.set("maxItems", sizeof...(I));
			return result;
		}

		template <class T> Value schema_of()
		{
			if constexpr (is_schema_named_v<T>)
			{
				if (schema_state<T>::depth > 0)
				{
					const char* name = schema_type_name<T>();

					if (name == nullptr) throw type_error("Recursive type has no schema name");

					schema_state<T>::used_ref = true;
					return schema::ref(name);
				}

				struct DepthGuard
				{
					DepthGuard()
					{
						schema_state<T>::used_ref = false;
						++schema_state<T>::depth;
					}

					~DepthGuard() { --schema_state<T>::depth; }
				} guard;

				Value body = Converter<T>::schema();

				if (schema_state<T>::used_ref) note_schema_def<T>(schema_type_name<T>(), body);

				return body;
			}
			else if constexpr (converter_has_schema<T>::value)
			{
				return Converter<T>::schema();
			}
			else
			{
				static_assert(converter_has_schema<T>::value,
					"No schema for this type. Add static Value schema() to jw::Converter<T>.");
				return Value::object();
			}
		}

	} // namespace detail

	namespace schema
	{

		// Draft 2020-12 schema of a registered type, or of a Converter<T> that defines schema().
		// Only the outermost call sets $schema. Call of<U>() from inside Converter<T>::schema() for another type.
		template <class T> Value of()
		{
			using Type = std::conditional_t<std::is_array_v<std::remove_reference_t<T>>,
				std::remove_reference_t<T>,
				std::decay_t<T>>;

			detail::SchemaScope scope;
			Value fragment = detail::schema_of<Type>();

			if (!scope.outer) return fragment;

			if (!fragment.is_object()) throw type_error("JSON schema must be an object");

			Value result = Value::object();
			result.set("$schema", "https://json-schema.org/draft/2020-12/schema");
			fragment.for_each_member([&](Value key, Value item) { result.set(from_json<std::string>(key), item); });

			if (detail::SchemaScope::defs != nullptr && !detail::SchemaScope::defs->empty())
			{
				Value definitions = Value::object();

				for (const auto& def : *detail::SchemaScope::defs) definitions.set(def.name, def.body);

				result.set("$defs", definitions);
			}

			return result;
		}

		// Same document as of<T>(). Every object property is left out of required, including nested objects and $defs.
		// Variant tag and key names stay required. Field types and tuple minItems stay the same.
		// Only the outermost call sets $schema.
		template <class T> Value optional_of()
		{
			struct Guard
			{
				Guard() { ++detail::optional_schema_depth; }
				~Guard() { --detail::optional_schema_depth; }
			} guard;

			return of<T>();
		}

	} // namespace schema

} // namespace jw

#define JW_DETAIL_FIELD(TYPE, FIELD) std::make_pair(#FIELD, &TYPE::FIELD)

#define JW_DETAIL_FIELDS_1(T, a)		 JW_DETAIL_FIELD(T, a)
#define JW_DETAIL_FIELDS_2(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_1(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_3(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_2(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_4(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_3(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_5(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_4(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_6(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_5(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_7(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_6(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_8(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_7(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_9(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_8(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_10(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_9(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_11(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_10(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_12(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_11(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_13(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_12(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_14(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_13(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_15(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_14(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_16(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_15(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_17(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_16(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_18(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_17(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_19(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_18(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_20(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_19(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_21(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_20(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_22(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_21(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_23(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_22(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_24(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_23(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_25(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_24(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_26(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_25(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_27(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_26(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_28(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_27(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_29(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_28(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_30(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_29(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_31(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_30(T, __VA_ARGS__)
#define JW_DETAIL_FIELDS_32(T, a, ...)	 JW_DETAIL_FIELD(T, a), JW_DETAIL_FIELDS_31(T, __VA_ARGS__)

#define JW_DETAIL_GET_MACRO(_1, \
	_2,                         \
	_3,                         \
	_4,                         \
	_5,                         \
	_6,                         \
	_7,                         \
	_8,                         \
	_9,                         \
	_10,                        \
	_11,                        \
	_12,                        \
	_13,                        \
	_14,                        \
	_15,                        \
	_16,                        \
	_17,                        \
	_18,                        \
	_19,                        \
	_20,                        \
	_21,                        \
	_22,                        \
	_23,                        \
	_24,                        \
	_25,                        \
	_26,                        \
	_27,                        \
	_28,                        \
	_29,                        \
	_30,                        \
	_31,                        \
	_32,                        \
	NAME,                       \
	...)                        \
	NAME

#define JW_DETAIL_FIELDS(T, ...)     \
	JW_DETAIL_GET_MACRO(__VA_ARGS__, \
		JW_DETAIL_FIELDS_32,         \
		JW_DETAIL_FIELDS_31,         \
		JW_DETAIL_FIELDS_30,         \
		JW_DETAIL_FIELDS_29,         \
		JW_DETAIL_FIELDS_28,         \
		JW_DETAIL_FIELDS_27,         \
		JW_DETAIL_FIELDS_26,         \
		JW_DETAIL_FIELDS_25,         \
		JW_DETAIL_FIELDS_24,         \
		JW_DETAIL_FIELDS_23,         \
		JW_DETAIL_FIELDS_22,         \
		JW_DETAIL_FIELDS_21,         \
		JW_DETAIL_FIELDS_20,         \
		JW_DETAIL_FIELDS_19,         \
		JW_DETAIL_FIELDS_18,         \
		JW_DETAIL_FIELDS_17,         \
		JW_DETAIL_FIELDS_16,         \
		JW_DETAIL_FIELDS_15,         \
		JW_DETAIL_FIELDS_14,         \
		JW_DETAIL_FIELDS_13,         \
		JW_DETAIL_FIELDS_12,         \
		JW_DETAIL_FIELDS_11,         \
		JW_DETAIL_FIELDS_10,         \
		JW_DETAIL_FIELDS_9,          \
		JW_DETAIL_FIELDS_8,          \
		JW_DETAIL_FIELDS_7,          \
		JW_DETAIL_FIELDS_6,          \
		JW_DETAIL_FIELDS_5,          \
		JW_DETAIL_FIELDS_4,          \
		JW_DETAIL_FIELDS_3,          \
		JW_DETAIL_FIELDS_2,          \
		JW_DETAIL_FIELDS_1,          \
		extra)(T, __VA_ARGS__)

// Register Type fields as a JSON object, in this order, up to 32. Call at global scope.
// A non-optional field is required. An empty std::optional is omitted on write and reads as nullopt.
#define JW_JSON_OBJECT(TYPE, ...)                                                                           \
	namespace jw                                                                                            \
	{                                                                                                       \
		template <> struct StructTraits<TYPE>                                                               \
		{                                                                                                   \
			static constexpr const char* type_name() { return #TYPE; }                                      \
			static constexpr auto fields() { return std::make_tuple(JW_DETAIL_FIELDS(TYPE, __VA_ARGS__)); } \
		};                                                                                                  \
	}

// Register Type fields as a JSON array tuple, in this order, up to 32. Call at global scope.
// The minimum length runs through the last field that is not std::optional. A missing tail slot of an optional field is nullopt.
#define JW_JSON_ARRAY(TYPE, ...)                                                                           \
	namespace jw                                                                                           \
	{                                                                                                      \
		template <> struct ArrayTraits<TYPE>                                                               \
		{                                                                                                  \
			static constexpr const char* type_name() { return #TYPE; }                                     \
			static constexpr auto fields() { return std::make_tuple(JW_DETAIL_FIELDS(TYPE, __VA_ARGS__)); } \
		};                                                                                                 \
	}

#define JW_DETAIL_DERIVED_SELECT(_1, \
	_2,                              \
	_3,                              \
	_4,                              \
	_5,                              \
	_6,                              \
	_7,                              \
	_8,                              \
	_9,                              \
	_10,                             \
	_11,                             \
	_12,                             \
	_13,                             \
	_14,                             \
	_15,                             \
	_16,                             \
	_17,                             \
	_18,                             \
	_19,                             \
	_20,                             \
	_21,                             \
	_22,                             \
	_23,                             \
	_24,                             \
	_25,                             \
	_26,                             \
	_27,                             \
	_28,                             \
	_29,                             \
	_30,                             \
	_31,                             \
	_32,                             \
	_33,                             \
	_34,                             \
	NAME,                            \
	...)                             \
	NAME

#define JW_DETAIL_OBJECT_DERIVED(TYPE, BASE, FIELDS)                                                                       \
	namespace jw                                                                                                           \
	{                                                                                                                      \
		template <> struct StructTraits<TYPE>                                                                              \
		{                                                                                                                  \
			static_assert(has_struct_traits<BASE>::value,                                                                  \
				"JW_JSON_OBJECT_DERIVED base must be registered with JW_JSON_OBJECT or JW_JSON_OBJECT_DERIVED");            \
			static_assert(std::is_convertible_v<TYPE*, const BASE*> && !std::is_same_v<TYPE, BASE>,                        \
				"JW_JSON_OBJECT_DERIVED type must publicly inherit its base");                                             \
			static constexpr const char* type_name() { return #TYPE; }                                                     \
			static constexpr auto fields() { return FIELDS; }                                                              \
		};                                                                                                                 \
	}

#define JW_DETAIL_OBJECT_DERIVED_0(TYPE, BASE) JW_DETAIL_OBJECT_DERIVED(TYPE, BASE, StructTraits<BASE>::fields())

#define JW_DETAIL_OBJECT_DERIVED_FIELDS(TYPE, BASE, ...) \
	JW_DETAIL_OBJECT_DERIVED(TYPE,                       \
		BASE,                                            \
		std::tuple_cat(StructTraits<BASE>::fields(), std::make_tuple(JW_DETAIL_FIELDS(TYPE, __VA_ARGS__))))

// Same object, with Base's fields first, then these fields. (Type, Base) alone appends no extra fields.
#define JW_JSON_OBJECT_DERIVED(...)       \
	JW_DETAIL_DERIVED_SELECT(__VA_ARGS__, \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_FIELDS,  \
		JW_DETAIL_OBJECT_DERIVED_0,       \
		extra)(__VA_ARGS__)

#define JW_DETAIL_ARRAY_DERIVED(TYPE, BASE, FIELDS)                                                                    \
	namespace jw                                                                                                       \
	{                                                                                                                  \
		template <> struct ArrayTraits<TYPE>                                                                           \
		{                                                                                                              \
			static_assert(has_array_traits<BASE>::value,                                                               \
				"JW_JSON_ARRAY_DERIVED base must be registered with JW_JSON_ARRAY or JW_JSON_ARRAY_DERIVED");           \
			static_assert(std::is_convertible_v<TYPE*, const BASE*> && !std::is_same_v<TYPE, BASE>,                    \
				"JW_JSON_ARRAY_DERIVED type must publicly inherit its base");                                          \
			static constexpr const char* type_name() { return #TYPE; }                                                 \
			static constexpr auto fields() { return FIELDS; }                                                          \
		};                                                                                                             \
	}

#define JW_DETAIL_ARRAY_DERIVED_0(TYPE, BASE) JW_DETAIL_ARRAY_DERIVED(TYPE, BASE, ArrayTraits<BASE>::fields())

#define JW_DETAIL_ARRAY_DERIVED_FIELDS(TYPE, BASE, ...) \
	JW_DETAIL_ARRAY_DERIVED(TYPE,                       \
		BASE,                                           \
		std::tuple_cat(ArrayTraits<BASE>::fields(), std::make_tuple(JW_DETAIL_FIELDS(TYPE, __VA_ARGS__))))

// Same tuple, with Base's positions first, then these positions. (Type, Base) alone appends no extra positions.
#define JW_JSON_ARRAY_DERIVED(...)        \
	JW_DETAIL_DERIVED_SELECT(__VA_ARGS__, \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_FIELDS,   \
		JW_DETAIL_ARRAY_DERIVED_0,        \
		extra)(__VA_ARGS__)

#define JW_DETAIL_ENUM(TYPE, NAME)                     \
	std::pair<TYPE, const char*> { TYPE::NAME, #NAME }

#define JW_DETAIL_ENUMS_1(T, a)		  JW_DETAIL_ENUM(T, a)
#define JW_DETAIL_ENUMS_2(T, a, ...)  JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_1(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_3(T, a, ...)  JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_2(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_4(T, a, ...)  JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_3(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_5(T, a, ...)  JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_4(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_6(T, a, ...)  JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_5(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_7(T, a, ...)  JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_6(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_8(T, a, ...)  JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_7(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_9(T, a, ...)  JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_8(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_10(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_9(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_11(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_10(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_12(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_11(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_13(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_12(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_14(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_13(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_15(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_14(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_16(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_15(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_17(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_16(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_18(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_17(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_19(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_18(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_20(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_19(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_21(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_20(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_22(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_21(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_23(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_22(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_24(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_23(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_25(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_24(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_26(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_25(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_27(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_26(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_28(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_27(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_29(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_28(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_30(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_29(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_31(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_30(T, __VA_ARGS__)
#define JW_DETAIL_ENUMS_32(T, a, ...) JW_DETAIL_ENUM(T, a), JW_DETAIL_ENUMS_31(T, __VA_ARGS__)

#define JW_DETAIL_ENUM_GET(_1, \
	_2,                        \
	_3,                        \
	_4,                        \
	_5,                        \
	_6,                        \
	_7,                        \
	_8,                        \
	_9,                        \
	_10,                       \
	_11,                       \
	_12,                       \
	_13,                       \
	_14,                       \
	_15,                       \
	_16,                       \
	_17,                       \
	_18,                       \
	_19,                       \
	_20,                       \
	_21,                       \
	_22,                       \
	_23,                       \
	_24,                       \
	_25,                       \
	_26,                       \
	_27,                       \
	_28,                       \
	_29,                       \
	_30,                       \
	_31,                       \
	_32,                       \
	NAME,                      \
	...)                       \
	NAME

#define JW_DETAIL_ENUMS(T, ...)     \
	JW_DETAIL_ENUM_GET(__VA_ARGS__, \
		JW_DETAIL_ENUMS_32,         \
		JW_DETAIL_ENUMS_31,         \
		JW_DETAIL_ENUMS_30,         \
		JW_DETAIL_ENUMS_29,         \
		JW_DETAIL_ENUMS_28,         \
		JW_DETAIL_ENUMS_27,         \
		JW_DETAIL_ENUMS_26,         \
		JW_DETAIL_ENUMS_25,         \
		JW_DETAIL_ENUMS_24,         \
		JW_DETAIL_ENUMS_23,         \
		JW_DETAIL_ENUMS_22,         \
		JW_DETAIL_ENUMS_21,         \
		JW_DETAIL_ENUMS_20,         \
		JW_DETAIL_ENUMS_19,         \
		JW_DETAIL_ENUMS_18,         \
		JW_DETAIL_ENUMS_17,         \
		JW_DETAIL_ENUMS_16,         \
		JW_DETAIL_ENUMS_15,         \
		JW_DETAIL_ENUMS_14,         \
		JW_DETAIL_ENUMS_13,         \
		JW_DETAIL_ENUMS_12,         \
		JW_DETAIL_ENUMS_11,         \
		JW_DETAIL_ENUMS_10,         \
		JW_DETAIL_ENUMS_9,          \
		JW_DETAIL_ENUMS_8,          \
		JW_DETAIL_ENUMS_7,          \
		JW_DETAIL_ENUMS_6,          \
		JW_DETAIL_ENUMS_5,          \
		JW_DETAIL_ENUMS_4,          \
		JW_DETAIL_ENUMS_3,          \
		JW_DETAIL_ENUMS_2,          \
		JW_DETAIL_ENUMS_1,          \
		extra)(T, __VA_ARGS__)

// Read and write Enum using these names, up to 32. A registered name is a JSON string.
// A JSON integer is the underlying value, including one that is not registered. Call at global scope.
#define JW_JSON_ENUM(TYPE, ...)                                                                        \
	namespace jw                                                                                       \
	{                                                                                                  \
		template <> struct EnumTraits<TYPE>                                                            \
		{                                                                                              \
			static constexpr const char* type_name() { return #TYPE; }                                 \
			static constexpr auto entries() { return std::array{JW_DETAIL_ENUMS(TYPE, __VA_ARGS__)}; } \
		};                                                                                             \
	}

#define JW_DETAIL_VARIANT_NAMES_1(a)	   #a
#define JW_DETAIL_VARIANT_NAMES_2(a, ...)  #a, JW_DETAIL_VARIANT_NAMES_1(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_3(a, ...)  #a, JW_DETAIL_VARIANT_NAMES_2(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_4(a, ...)  #a, JW_DETAIL_VARIANT_NAMES_3(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_5(a, ...)  #a, JW_DETAIL_VARIANT_NAMES_4(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_6(a, ...)  #a, JW_DETAIL_VARIANT_NAMES_5(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_7(a, ...)  #a, JW_DETAIL_VARIANT_NAMES_6(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_8(a, ...)  #a, JW_DETAIL_VARIANT_NAMES_7(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_9(a, ...)  #a, JW_DETAIL_VARIANT_NAMES_8(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_10(a, ...) #a, JW_DETAIL_VARIANT_NAMES_9(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_11(a, ...) #a, JW_DETAIL_VARIANT_NAMES_10(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_12(a, ...) #a, JW_DETAIL_VARIANT_NAMES_11(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_13(a, ...) #a, JW_DETAIL_VARIANT_NAMES_12(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_14(a, ...) #a, JW_DETAIL_VARIANT_NAMES_13(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_15(a, ...) #a, JW_DETAIL_VARIANT_NAMES_14(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_16(a, ...) #a, JW_DETAIL_VARIANT_NAMES_15(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_17(a, ...) #a, JW_DETAIL_VARIANT_NAMES_16(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_18(a, ...) #a, JW_DETAIL_VARIANT_NAMES_17(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_19(a, ...) #a, JW_DETAIL_VARIANT_NAMES_18(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_20(a, ...) #a, JW_DETAIL_VARIANT_NAMES_19(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_21(a, ...) #a, JW_DETAIL_VARIANT_NAMES_20(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_22(a, ...) #a, JW_DETAIL_VARIANT_NAMES_21(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_23(a, ...) #a, JW_DETAIL_VARIANT_NAMES_22(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_24(a, ...) #a, JW_DETAIL_VARIANT_NAMES_23(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_25(a, ...) #a, JW_DETAIL_VARIANT_NAMES_24(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_26(a, ...) #a, JW_DETAIL_VARIANT_NAMES_25(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_27(a, ...) #a, JW_DETAIL_VARIANT_NAMES_26(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_28(a, ...) #a, JW_DETAIL_VARIANT_NAMES_27(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_29(a, ...) #a, JW_DETAIL_VARIANT_NAMES_28(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_30(a, ...) #a, JW_DETAIL_VARIANT_NAMES_29(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_31(a, ...) #a, JW_DETAIL_VARIANT_NAMES_30(__VA_ARGS__)
#define JW_DETAIL_VARIANT_NAMES_32(a, ...) #a, JW_DETAIL_VARIANT_NAMES_31(__VA_ARGS__)

#define JW_DETAIL_VARIANT_NAMES(...) \
	JW_DETAIL_GET_MACRO(__VA_ARGS__, \
		JW_DETAIL_VARIANT_NAMES_32,  \
		JW_DETAIL_VARIANT_NAMES_31,  \
		JW_DETAIL_VARIANT_NAMES_30,  \
		JW_DETAIL_VARIANT_NAMES_29,  \
		JW_DETAIL_VARIANT_NAMES_28,  \
		JW_DETAIL_VARIANT_NAMES_27,  \
		JW_DETAIL_VARIANT_NAMES_26,  \
		JW_DETAIL_VARIANT_NAMES_25,  \
		JW_DETAIL_VARIANT_NAMES_24,  \
		JW_DETAIL_VARIANT_NAMES_23,  \
		JW_DETAIL_VARIANT_NAMES_22,  \
		JW_DETAIL_VARIANT_NAMES_21,  \
		JW_DETAIL_VARIANT_NAMES_20,  \
		JW_DETAIL_VARIANT_NAMES_19,  \
		JW_DETAIL_VARIANT_NAMES_18,  \
		JW_DETAIL_VARIANT_NAMES_17,  \
		JW_DETAIL_VARIANT_NAMES_16,  \
		JW_DETAIL_VARIANT_NAMES_15,  \
		JW_DETAIL_VARIANT_NAMES_14,  \
		JW_DETAIL_VARIANT_NAMES_13,  \
		JW_DETAIL_VARIANT_NAMES_12,  \
		JW_DETAIL_VARIANT_NAMES_11,  \
		JW_DETAIL_VARIANT_NAMES_10,  \
		JW_DETAIL_VARIANT_NAMES_9,   \
		JW_DETAIL_VARIANT_NAMES_8,   \
		JW_DETAIL_VARIANT_NAMES_7,   \
		JW_DETAIL_VARIANT_NAMES_6,   \
		JW_DETAIL_VARIANT_NAMES_5,   \
		JW_DETAIL_VARIANT_NAMES_4,   \
		JW_DETAIL_VARIANT_NAMES_3,   \
		JW_DETAIL_VARIANT_NAMES_2,   \
		JW_DETAIL_VARIANT_NAMES_1,   \
		extra)(__VA_ARGS__)

#define JW_DETAIL_VARIANT_COUNT_I(_1, \
	_2,                               \
	_3,                               \
	_4,                               \
	_5,                               \
	_6,                               \
	_7,                               \
	_8,                               \
	_9,                               \
	_10,                              \
	_11,                              \
	_12,                              \
	_13,                              \
	_14,                              \
	_15,                              \
	_16,                              \
	_17,                              \
	_18,                              \
	_19,                              \
	_20,                              \
	_21,                              \
	_22,                              \
	_23,                              \
	_24,                              \
	_25,                              \
	_26,                              \
	_27,                              \
	_28,                              \
	_29,                              \
	_30,                              \
	_31,                              \
	_32,                              \
	N,                                \
	...)                              \
	N

#define JW_DETAIL_VARIANT_COUNT(...) \
	JW_DETAIL_VARIANT_COUNT_I(__VA_ARGS__, 32, 31, 30, 29, 28, 27, 26, 25, 24, 23, 22, 21, 20, 19, 18, 17, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, extra)

// std::variant selected by object field "tag". Names follow alternative order, up to 32. Call at global scope.
// The type is a using-alias or a class that publicly inherits std::variant. A comma in that type splits the macro.
#define JW_JSON_VARIANT_TAG(TYPE, FIELD, ...)                                                                               \
	namespace jw                                                                                                            \
	{                                                                                                                       \
		template <> struct VariantTraits<TYPE>                                                                              \
		{                                                                                                                   \
			static constexpr const char* type_name() { return #TYPE; }                                                       \
			static constexpr const char* tag() { return #FIELD; }                                                           \
			static constexpr auto names()                                                                                   \
			{                                                                                                               \
				return std::array<const char*, JW_DETAIL_VARIANT_COUNT(__VA_ARGS__)>{JW_DETAIL_VARIANT_NAMES(__VA_ARGS__)}; \
			}                                                                                                               \
		};                                                                                                                  \
	}

// Same variant, selected by a single object key. Each name is that alternative's only key.
// The type is a using-alias or a class that publicly inherits std::variant. A comma in that type splits the macro.
#define JW_JSON_VARIANT_KEY(TYPE, ...)                                                                                      \
	namespace jw                                                                                                            \
	{                                                                                                                       \
		template <> struct VariantTraits<TYPE>                                                                              \
		{                                                                                                                   \
			static constexpr const char* type_name() { return #TYPE; }                                                       \
			static constexpr auto names()                                                                                   \
			{                                                                                                               \
				return std::array<const char*, JW_DETAIL_VARIANT_COUNT(__VA_ARGS__)>{JW_DETAIL_VARIANT_NAMES(__VA_ARGS__)}; \
			}                                                                                                               \
		};                                                                                                                  \
	}
