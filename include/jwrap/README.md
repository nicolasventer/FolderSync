# jwrap

## Description

jwrap is a **C++ library** that lets you **read and write JSON** and convert between JSON and your own types. It wraps [yyjson](https://github.com/ibireme/yyjson) (version: 19th October 2026, commit: 556bf1c).

## Features

- Parse JSON text into a mutable `jw::Value`, build objects and arrays, and serialize them
- Typed `get`, `try_get`, `at`, and `set` / `push`, with exceptions for missing keys, type mismatches, and out-of-range numbers
- `std::optional`: a missing key or JSON null reads as `nullopt`, and an empty optional is omitted from an object
- `std::filesystem::path` is a JSON string from `path.string()`, using the native encoding and separators
- `std::vector`, `std::set`, `std::array`, C arrays, `std::map`, and `std::vector<std::pair>`
- Struct fields registered with `JW_JSON_OBJECT` (up to 32 fields), `JW_JSON_OBJECT_DERIVED` to append a derived struct's fields after one public base, or a custom `jw::Converter`
- `jw::override_from_json` updates an existing value from the fields that are present. New keys, new vector or set elements, `$replace`, and a changed variant type use `from_json`
- Tuple fields registered with `JW_JSON_ARRAY` (up to 32 fields), or `JW_JSON_ARRAY_DERIVED` to append a derived tuple's positions after one public base. The minimum length runs through the last field that is not `std::optional`, and each position is labeled with `description`
- Enums registered with `JW_JSON_ENUM` (up to 32 enumerators). A registered name is a JSON string. A JSON integer is the underlying value, including one that is not registered, and that value is written as the integer
- `std::variant` registered with `JW_JSON_VARIANT_TAG` (a field value selects the alternative) or `JW_JSON_VARIANT_KEY` (a single key selects it), up to 32 alternatives. The type is a using-alias or a class that publicly inherits `std::variant`
- JSON Schema draft 2020-12 from those registrations through `jw::schema::of<T>()`, or from `Converter<T>::schema()`
- Optional parse flags for comments and trailing commas
- Compact output, 4-space pretty print, and 2-space pretty print
- Access to the underlying `yyjson_mut_val` and `yyjson_mut_doc`
- Fast and dependency-free (yyjson is included in the repo)

## Installation

1. Add the `jwrap` folder to your include path, or include it by its path from the project root.
2. Include [`jwrap.hpp`](jwrap/jwrap.hpp) where you use the library.
3. Compile [`yyjson.c`](jwrap/yyjson/yyjson.c) in **exactly one** translation unit. The example does that by including the `.c` file:

```cpp
#include "jwrap/jwrap.hpp"
#include "jwrap/yyjson/yyjson.c"
```

You can instead pass `jwrap/yyjson/yyjson.c` to the compiler and include only the header in your sources.

**Getting the code:** Clone this repo or download the `jwrap` folder via [this link](https://download-directory.github.io/?url=https%3A%2F%2Fgithub.com%2Fnicolasventer%2Fyyjson-wrap%2Ftree%2Fmain%2Fjwrap). The yyjson sources are included under `jwrap/yyjson/`; you can also fetch the latest from the [yyjson repo](https://github.com/ibireme/yyjson/tree/master/src) if needed.

### Requirements

- **C++17** or later
- No external dependencies (yyjson is vendored in the repository)

## Example

Build the example with `build.bat` or `./build.sh`.

Content of [example_macros.cpp](example_macros.cpp)

```cpp
#include "jwrap/jwrap.hpp"
#include "jwrap/yyjson/yyjson.c"
#include <iostream>
#include <optional>
#include <string>
#include <vector>

struct Address
{
	std::string city;
	int zip;
};

JW_JSON_OBJECT(Address, city, zip)

enum class Role
{
	Admin,
	Member,
};

JW_JSON_ENUM(Role, Admin, Member)

struct Point
{
	int x;
	std::optional<int> y;
	std::optional<int> z;
};

JW_JSON_ARRAY(Point, x, y, z)

struct User
{
	std::string name;
	int age;
	Role role;
	std::vector<std::string> tags;
	Address address;
	Point position;
};

JW_JSON_OBJECT(User, name, age, role, tags, address, position)

int main()
{
	User original{"Alice", 30, Role::Member, {"cpp", "yyjson"}, {"Singapore", 123456}, {1, 2, std::nullopt}};

	// C++ struct -> JSON
	auto value = jw::to_value(original);
	std::string text = jw::stringify(value, true);

	std::cout << text << "\n\n";

	// JSON -> C++ struct
	auto parsed = jw::parse(text);
	User copy = jw::from_json<User>(parsed);

	std::cout << copy.name << '\n';
	std::cout << copy.age << '\n';
	std::cout << (copy.role == Role::Admin ? "Admin" : "Member") << '\n';
	std::cout << copy.address.city << '\n';
	std::cout << copy.tags.at(0) << '\n';
	std::cout << copy.position.x << '\n';
	std::cout << *copy.position.y << '\n';
	std::cout << (copy.position.z.has_value() ? "z set" : "z empty") << '\n';
}
```

**Output:**

```
{
    "name": "Alice",
    "age": 30,
    "role": "Member",
    "tags": [
        "cpp",
        "yyjson"
    ],
    "address": {
        "city": "Singapore",
        "zip": 123456
    },
    "position": [
        1,
        2
    ]
}

Alice
30
Member
Singapore
cpp
1
2
z empty
```

## Testing

Tests use [doctest](https://github.com/doctest/doctest) and live under `tests/`. From the project root:

```bat
tests\exec_test.bat
```

This compiles `tests/testMain.cpp` and runs the resulting executable. A coverage script is also available at `tests/exec_cov.bat`.

## Usage

### API

```cpp
// Parse text into a Value. flags defaults to e_read_flag::none.
// Use allow_comments, allow_trailing_commas, or allow_comments_and_trailing_commas. Throws parse_error.
jw::Value jw::parse(const std::string& text, jw::e_read_flag flags = jw::e_read_flag::none);

// Empty JSON object. Same as Value::object(). Chain set() to add members.
jw::Value jw::object();

// Empty JSON array. Same as Value::array(). Chain push() to append items.
jw::Value jw::array();

// Serialize value. pretty == false is compact; true is 4-space pretty print. Same as value.dump(pretty).
std::string jw::stringify(const jw::Value& value, bool pretty = false);

// Serialize with e_write_flag: compact, pretty (4 spaces), or pretty_two_spaces.
std::string jw::stringify(const jw::Value& value, jw::e_write_flag flags);

// JSON null. Value() and Value::null() are the same.
jw::Value::Value();

// JSON null. Value() and Value::null() are the same.
static jw::Value jw::Value::null();

// Empty JSON object. jw::object() calls this.
static jw::Value jw::Value::object();

// Empty JSON array. jw::array() calls this.
static jw::Value jw::Value::array();

// Parse text into a Value. flags defaults to e_read_flag::none.
// Use allow_comments, allow_trailing_commas, or allow_comments_and_trailing_commas. Throws parse_error.
static jw::Value jw::Value::parse(const std::string& text, jw::e_read_flag flags = jw::e_read_flag::none);

// Serialize with e_write_flag: compact, pretty (4 spaces), or pretty_two_spaces.
std::string value.dump(jw::e_write_flag flags) const;

// Serialize this value. pretty == false is compact; true is 4-space pretty print.
std::string value.dump(bool pretty = false) const;

// True when this value is JSON null.
bool value.is_null() const;

// True when this value is a JSON object.
bool value.is_object() const;

// True when this value is a JSON array.
bool value.is_array() const;

// True when this value is a JSON string.
bool value.is_string() const;

// True when this value is a JSON number, integer or floating point.
bool value.is_number() const;

// True when this value is a JSON boolean.
bool value.is_bool() const;

// Member count of an object, element count of an array, otherwise 0.
std::size_t value.size() const;

// True when this object contains key. False for a missing key or when this value is not an object.
bool value.has_key(const std::string& key) const;

// Object member. Throws jw::error when this value is not an object, and missing_key when key is absent.
jw::Value value.operator[](const std::string& key) const;

// Array element. Throws jw::error when this value is not an array, and std::out_of_range when index is past the end.
jw::Value value.operator[](std::size_t index) const;

// Insert or replace key. An empty std::optional removes the key. Returns *this so calls can chain.
template <class T> jw::Value& value.set(const std::string& key, const T& item);

// String literal overload. A null const char* writes JSON null.
jw::Value& value.set(const std::string& key, const char* item);

// Append an element. Returns *this so calls can chain. Throws jw::error when this value is not an array.
template <class T> jw::Value& value.push(const T& item);

// Read array element index as T. Throws std::out_of_range when index is past the end, and jw::error when this value is not an array.
template <class T> T value.at(std::size_t index) const;

// Read object member key as T. std::optional<U> is nullopt when the key is missing or the value is null.
// A missing key for any other T throws missing_key. A present value of the wrong type throws.
template <class T> T value.get(const std::string& key) const;

// Decode this value as T. Same as jw::from_json<T>(value).
template <class T> T value.get() const;

// nullopt only when key is missing. A present null or a wrong type still throws.
template <class T> std::optional<T> value.try_get(const std::string& key) const;

// Copy a JSON array into a C array of length N. Throws type_error when the length differs.
template <class T, std::size_t N> void value.read_to(T (&destination)[N]) const;

// Underlying yyjson_mut_val*. Do not free it.
yyjson_mut_val* value.mut_val() const noexcept;

// Underlying yyjson_mut_doc* owned by this value. Do not free it.
yyjson_mut_doc* value.mut_doc() const noexcept;

// Encode a C++ value. Built-ins include string, filesystem path, bool, numbers, nullptr, optional, vector, array, C array, map, and vector of pairs.
// Registered types and Converter<T> work too.
template <class T> jw::Value jw::to_value(const T& value);

// Decode value as T. Read a C array with read_to. Throws type_error, missing_key, or std::out_of_range.
template <class T> T jw::from_json(const jw::Value& value);

// Update data from the fields or elements that are present. Omitted ones stay.
// A new key, a new vector element, $replace, or a changed variant alternative is read with from_json.
template <class T> void jw::override_from_json(T& data, const jw::Value& value);

// Register Type fields as a JSON object, in this order, up to 32. Call at global scope.
// A non-optional field is required. An empty std::optional is omitted on write and reads as nullopt.
JW_JSON_OBJECT(Type, field, ...)

// Same object, with Base's fields first, then these fields. (Type, Base) alone appends no extra fields.
JW_JSON_OBJECT_DERIVED(Type, Base, field, ...)

// Register Type fields as a JSON array tuple, in this order, up to 32. Call at global scope.
// The minimum length runs through the last field that is not std::optional. A missing tail slot of an optional field is nullopt.
JW_JSON_ARRAY(Type, field, ...)

// Same tuple, with Base's positions first, then these positions. (Type, Base) alone appends no extra positions.
JW_JSON_ARRAY_DERIVED(Type, Base, field, ...)

// Read and write Enum using these names, up to 32. A registered name is a JSON string.
// A JSON integer is the underlying value, including one that is not registered. Call at global scope.
JW_JSON_ENUM(Enum, Name, ...)

// std::variant selected by object field "tag". Names follow alternative order, up to 32. Call at global scope.
// The type is a using-alias or a class that publicly inherits std::variant. A comma in that type splits the macro.
JW_JSON_VARIANT_TAG(Variant, tag, name, ...)

// Same variant, selected by a single object key. Each name is that alternative's only key.
// The type is a using-alias or a class that publicly inherits std::variant. A comma in that type splits the macro.
JW_JSON_VARIANT_KEY(Variant, name, ...)

// Specialize in namespace jw for a type the macros do not cover.
// encode builds JSON, decode reads it, override_decode applies a partial update, and schema() feeds schema::of<T>().
template <> struct jw::Converter<T>
{
	static jw::Value encode(const T& value);
	static T decode(const jw::Value& value);
	static void override_decode(T& data, const jw::Value& value);
	static jw::Value schema();
};

// {"type": "string"}
jw::Value jw::schema::string();

// {"type": "boolean"}
jw::Value jw::schema::boolean();

// {"type": "integer"}
jw::Value jw::schema::integer();

// {"type": "number"}
jw::Value jw::schema::number();

// {"type": "null"}
jw::Value jw::schema::null();

// {} Accepts any JSON value.
jw::Value jw::schema::any();

// {"type":"array","items":items}. Pass min_length and max_length to add minItems and maxItems.
jw::Value jw::schema::array(const jw::Value& items,
	std::optional<std::size_t> min_length = std::nullopt,
	std::optional<std::size_t> max_length = std::nullopt);

// {"type":"object","additionalProperties":value_schema}
jw::Value jw::schema::map(const jw::Value& value_schema);

// A property for schema::object. The name is listed in required.
// During optional_of<T>(), the name is left out of required.
jw::schema::field jw::schema::required(const char* name, jw::Value schema);

// A property for schema::object. The name is left out of required.
// It does not allow null; wrap the field schema in nullable for that.
jw::schema::field jw::schema::optional(const char* name, jw::Value schema);

// {"type":"object","properties":{...}}, plus required when any field is required.
jw::Value jw::schema::object(std::initializer_list<jw::schema::field> fields);

// {"type":"string","enum":[names]}
jw::Value jw::schema::enumeration(std::initializer_list<const char*> names);

// {"anyOf":[...]}
jw::Value jw::schema::any_of(std::initializer_list<jw::Value> branches);

// {"oneOf":[...]}
jw::Value jw::schema::one_of(std::initializer_list<jw::Value> branches);

// {"allOf":[...]}
jw::Value jw::schema::all_of(std::initializer_list<jw::Value> branches);

// anyOf of that schema and {"type":"null"}.
jw::Value jw::schema::nullable(const jw::Value& schema);

// {"$ref":"#/$defs/name"}. ~ and / in name are escaped.
// origin prepends a document URI: ref("Node", "tree.json") is tree.json#/$defs/Node.
jw::Value jw::schema::ref(const char* name, const char* origin = nullptr);

// The schema plus $defs built from the name/schema pairs. An empty list returns schema unchanged.
jw::Value jw::schema::defs(jw::Value schema, std::initializer_list<std::pair<const char*, jw::Value>> definitions);

// Draft 2020-12 schema of a registered type, or of a Converter<T> that defines schema().
// Only the outermost call sets $schema. Call of<U>() from inside Converter<T>::schema() for another type.
template <class T> jw::Value jw::schema::of();

// Same document as of<T>(). Every object property is left out of required, including nested objects and $defs.
// Variant tag and key names stay required. Field types and tuple minItems stay the same.
// Only the outermost call sets $schema.
template <class T> jw::Value jw::schema::optional_of();
```

### Reading JSON

```cpp
jw::Value root = jw::parse(jsonString);

std::string name = root.get<std::string>("name");
int age = root["age"].get<int>();
std::vector<std::string> hobbies = root.get<std::vector<std::string>>("hobbies");

if (root.has_key("address")) {
    std::string city = root["address"]["city"].get<std::string>();
}

// nullopt when the key is absent. A present null or a wrong type still throws.
std::optional<int> maybeAge = root.try_get<int>("age");

// nullopt when the key is absent or the value is JSON null.
std::optional<int> score = root.get<std::optional<int>>("score");
```

Parse comments and trailing commas with `jw::e_read_flag`:

```cpp
jw::Value relaxed = jw::parse(
    text, jw::e_read_flag::allow_comments_and_trailing_commas);
```

`e_read_flag` also has `allow_comments` and `allow_trailing_commas`.

### Writing JSON

```cpp
jw::Value root = jw::object();
root.set("name", "Alice").set("age", 25);

jw::Value hobbies = jw::array();
hobbies.push("reading").push("coding");
root.set("hobbies", hobbies);

// An empty optional removes the key. A present one writes the value.
root.set("score", std::optional<int>{7});
root.set("nickname", std::optional<std::string>{});

std::string compact = root.dump();
std::string pretty = root.dump(true); // 4 spaces
std::string twoSpaces = root.dump(jw::e_write_flag::pretty_two_spaces);
```

`jw::stringify` is the same as `dump`. `set` replaces an existing key.

### Containers

```cpp
std::map<std::string, int> metadata{{"level", 2}};
root.set("metadata", metadata);

std::set<int> ids{3, 1, 2};
root.set("ids", ids);

std::vector<std::pair<std::string, int>> ordered{{"b", 2}, {"a", 1}};
root.set("ordered", ordered);

std::array<int, 3> scores{1, 2, 3};
root.set("scores", scores);

int raw[3] = {4, 5, 6};
root.set("raw", raw);
int destination[3] = {};
root["raw"].read_to(destination);
```

Object keys must encode as JSON strings. A `std::map` is ordered by key. A `std::vector<std::pair>` keeps insertion order. A `std::set` is a JSON array in comparator order, and a duplicate element throws `jw::type_error`. `std::array` and `read_to` throw when the JSON array length does not match.

### Custom types

```cpp
struct Address {
    std::string city;
    int zip;
};

JW_JSON_OBJECT(Address, city, zip)

struct LabeledAddress : Address {
    std::string label;
};

JW_JSON_OBJECT_DERIVED(LabeledAddress, Address, label)

struct Point {
    int x;
    std::optional<int> y;
    std::optional<int> z;
};

JW_JSON_ARRAY(Point, x, y, z)

struct WeightedPoint : Point {
    std::optional<int> w;
};

JW_JSON_ARRAY_DERIVED(WeightedPoint, Point, w)

enum class Status { Ok, Error };

JW_JSON_ENUM(Status, Ok, Error)

struct Circle {
    double radius;
};

struct Rect {
    double w;
    double h;
};

JW_JSON_OBJECT(Circle, radius)
JW_JSON_OBJECT(Rect, w, h)

using Shape = std::variant<Circle, Rect>;

JW_JSON_VARIANT_TAG(Shape, type, circle, rect)

using Setting = std::variant<int, std::string>;

JW_JSON_VARIANT_KEY(Setting, number, text)

struct Place : std::variant<Address, Point> {
    using variant::variant;
};

JW_JSON_VARIANT_KEY(Place, address, point)
```

| Definition | C++ | JSON |
| --- | --- | --- |
| `JW_JSON_OBJECT(Address, city, zip)` | `Address{"Singapore", 123456}`<br />`Address` | `{"city": "Singapore", "zip": 123456}`<br />`missing_key` |
| `JW_JSON_OBJECT_DERIVED(LabeledAddress, Address, label)` | `LabeledAddress{{"Singapore", 123456}, "home"}` | `{"city": "Singapore", "zip": 123456, "label": "home"}` |
| `JW_JSON_ARRAY(Point, x, y, z)` | `{1, std::nullopt, std::nullopt}`<br />`{1, 2, std::nullopt}`<br />`{1, 2, 3}`<br />`{1, std::nullopt, 3}`<br />`Point` | `[1]`<br />`[1, 2]`<br />`[1, 2, 3]`<br />`[1, null, 3]`<br />`type_error` |
| `JW_JSON_ARRAY_DERIVED(WeightedPoint, Point, w)` | `{1, std::nullopt, std::nullopt, std::nullopt}`<br />`{1, std::nullopt, std::nullopt, 4}` | `[1]`<br />`[1, null, null, 4]` |
| `JW_JSON_ENUM(Status, Ok, Error)` | `Status::Ok`<br />`static_cast<Status>(2)`<br />`Status` | `"Ok"`<br />`2`<br />`type_error` |
| `JW_JSON_VARIANT_TAG(Shape, type, circle, rect)` | `Shape{Circle{0.5}}`<br />`Shape{Rect{2, 3}}`<br />`Shape{Circle{0.5}}`<br />`Shape`<br />`Shape` | `{"type": "circle", "radius": 0.5}`<br />`{"type": "rect", "w": 2, "h": 3}`<br />`{"radius": 0.5, "type": "circle"}`<br />`missing_key`<br />`type_error` |
| `JW_JSON_VARIANT_KEY(Setting, number, text)` | `Setting{1}`<br />`Setting{"hi"}`<br />`Setting` | `{"number": 1}`<br />`{"text": "hi"}`<br />`type_error` |
| `JW_JSON_VARIANT_KEY(Place, address, point)` | `Place{Address{"Singapore", 123456}}`<br />`Place{Point{1, 2, std::nullopt}}` | `{"address": {"city": "Singapore", "zip": 123456}}`<br />`{"point": [1, 2]}` |

### Custom converter

This is how to create a custom converter. `Point` is stored as `[x, y]` through `jw::Converter<Point>`.

Content of [example_converter.cpp](example_converter.cpp)

```cpp
#include "jwrap/jwrap.hpp"
#include "jwrap/yyjson/yyjson.c"
#include <iostream>
#include <string>

struct Point
{
	int x;
	int y;
};

namespace jw
{
	template <> struct Converter<Point>
	{
		static Value encode(const Point& point)
		{
			Value result = array();
			result.push(point.x).push(point.y);
			return result;
		}

		static Point decode(const Value& value)
		{
			if (!value.is_array() || value.size() != 2) throw type_error("Expected JSON array [x, y]");

			return Point{value.at<int>(0), value.at<int>(1)};
		}

		static void override_decode(Point& point, const Value& value)
		{
			if (value.is_object())
			{
				if (!value.has_key("$replace") || !value["$replace"].is_bool() || !value["$replace"].get<bool>())
				{
					throw type_error("$replace must be true");
				}

				if (!value.has_key("$value")) throw missing_key("Missing JSON key: $value");

				point = decode(value["$value"]);
				return;
			}

			if (!value.is_array() || value.size() > 2) throw type_error("Expected JSON array [x, y]");

			if (value.size() > 0) point.x = value.at<int>(0);
			if (value.size() > 1) point.y = value.at<int>(1);
		}

		static Value schema() { return schema::array(schema::integer(), 2, 2); }
	};
}

struct Marker
{
	std::string name;
	Point position;
};

JW_JSON_OBJECT(Marker, name, position)

int main()
{
	Marker original{"origin", {1, 2}};

	// C++ struct -> JSON
	auto value = jw::to_value(original);
	std::string text = jw::stringify(value, true);

	std::cout << text << "\n\n";

	// JSON -> C++ struct
	auto parsed = jw::parse(text);
	Marker copy = jw::from_json<Marker>(parsed);

	std::cout << copy.name << '\n';
	std::cout << copy.position.x << '\n';
	std::cout << copy.position.y << '\n';

	std::cout << '\n' << jw::stringify(jw::schema::of<Marker>(), true) << '\n';
}
```

**Output:**

```
{
    "name": "origin",
    "position": [
        1,
        2
    ]
}

origin
1
2

{
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "title": "Marker",
    "type": "object",
    "properties": {
        "name": {
            "type": "string"
        },
        "position": {
            "type": "array",
            "items": {
                "type": "integer"
            },
            "minItems": 2,
            "maxItems": 2
        }
    },
    "required": [
        "name",
        "position"
    ]
}
```

### JSON Schema

`jw::schema::of<T>()` returns a JSON Schema draft 2020-12 document. Types registered with `JW_JSON_OBJECT`, `JW_JSON_OBJECT_DERIVED`, `JW_JSON_ARRAY`, `JW_JSON_ARRAY_DERIVED`, `JW_JSON_ENUM`, `JW_JSON_VARIANT_TAG`, or `JW_JSON_VARIANT_KEY` need no extra registration. Only the outermost `of<T>()` sets `$schema`.

`jw::schema::optional_of<T>()` is that same document with every object property left out of `required`, including nested objects and `$defs`, while variant tag and key names stay required and field types and tuple `minItems` stay the same.

```cpp
struct Address {
    std::string city;
    int zip;
};

JW_JSON_OBJECT(Address, city, zip)

enum class Role { Admin, Member };

JW_JSON_ENUM(Role, Admin, Member)

struct Point {
    int x;
    std::optional<int> y;
    std::optional<int> z;
};

JW_JSON_ARRAY(Point, x, y, z)

struct User {
    std::string name;
    int age;
    Role role;
    std::vector<std::string> tags;
    Address address;
    Point position;
};

JW_JSON_OBJECT(User, name, age, role, tags, address, position)

jw::Value schema = jw::schema::of<User>();
std::string text = jw::stringify(schema, true);
```

**Output:**

```json
{
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "title": "User",
    "type": "object",
    "properties": {
        "name": {
            "type": "string"
        },
        "age": {
            "type": "integer"
        },
        "role": {
            "title": "Role",
            "anyOf": [
                {
                    "type": "string",
                    "enum": [
                        "Admin",
                        "Member"
                    ]
                },
                {
                    "type": "integer"
                }
            ]
        },
        "tags": {
            "type": "array",
            "items": {
                "type": "string"
            }
        },
        "address": {
            "title": "Address",
            "type": "object",
            "properties": {
                "city": {
                    "type": "string"
                },
                "zip": {
                    "type": "integer"
                }
            },
            "required": [
                "city",
                "zip"
            ]
        },
        "position": {
            "title": "Point",
            "type": "array",
            "prefixItems": [
                {
                    "description": "x",
                    "type": "integer"
                },
                {
                    "description": "y",
                    "anyOf": [
                        {
                            "type": "integer"
                        },
                        {
                            "type": "null"
                        }
                    ]
                },
                {
                    "description": "z",
                    "anyOf": [
                        {
                            "type": "integer"
                        },
                        {
                            "type": "null"
                        }
                    ]
                }
            ],
            "items": false,
            "minItems": 1,
            "maxItems": 3
        }
    },
    "required": [
        "name",
        "age",
        "role",
        "tags",
        "address",
        "position"
    ]
}
```

| Registration | JSON Schema |
| --- | --- |
| `JW_JSON_OBJECT` | `"type": "object"`. `properties` follow registration order. A field that is not `std::optional` is listed in `required`. A `std::optional` field is left out of `required` and accepts the inner type or null, because a missing key and JSON null both read as `nullopt`. Extra keys stay allowed. |
| `JW_JSON_OBJECT_DERIVED` | One object. Fields are the base fields, then the derived fields. |
| `JW_JSON_ARRAY` | A tuple. `prefixItems` follows field order, and each `description` is the field name. `items` is false. `minItems` runs through the last field that is not `std::optional`. `maxItems` is the field count. An optional position accepts the inner type or null, because a present null and a missing tail slot both read as `nullopt`. |
| `JW_JSON_ARRAY_DERIVED` | One tuple. Positions are the base positions, then the derived positions. |
| `JW_JSON_ENUM` | `anyOf` of a string `enum` of the registered names, in registration order, and `{"type": "integer"}`. Any integer is accepted. |
| `JW_JSON_VARIANT_TAG` | `oneOf`. Each branch is that alternative's object schema plus a `const` tag, and the tag is required. An alternative that does not encode as an object throws `jw::type_error` while the schema is built. |
| `JW_JSON_VARIANT_KEY` | `oneOf` of single-key objects. Each branch sets `additionalProperties` to false. |
| Class that inherits `std::variant` | Still `oneOf`, under its own `title`. |
| `std::vector` | Array of the element schema. |
| `std::set` | Array of the element schema with `uniqueItems` true. |
| `std::array`, C array | Array with `minItems` and `maxItems`. |
| `std::map`, `std::vector<std::pair>` | Object whose `additionalProperties` is the value schema. |
| Type that contains itself | The nested occurrence, such as `std::vector<Node> children` on a `Node`, is a `$ref` into `$defs`. The macros store the type name for `title` and for that `$defs` key. |
| Traits specialization without `type_name()` | Schema with no title. A recursive type still needs the name. |

```cpp
jw::schema::object({
    jw::schema::required("name", jw::schema::string()),
    jw::schema::optional("nickname", jw::schema::nullable(jw::schema::string())),
});
```

```cpp
jw::Value node = jw::schema::object({
    jw::schema::required("label", jw::schema::string()),
    jw::schema::required("children", jw::schema::array(jw::schema::ref("Node"))),
});

jw::Value tree = jw::schema::defs(node, {{"Node", node}});
```

| Function | JSON Schema |
| --- | --- |
| `jw::schema::string()` | `{"type": "string"}` |
| `jw::schema::boolean()` | `{"type": "boolean"}` |
| `jw::schema::integer()` | `{"type": "integer"}` |
| `jw::schema::number()` | `{"type": "number"}` |
| `jw::schema::null()` | `{"type": "null"}` |
| `jw::schema::any()` | `{}` |
| `jw::schema::array(items)` | `{"type": "array", "items": items}`. A minimum and a maximum add `minItems` and `maxItems`. The converter `Point` is `jw::schema::array(jw::schema::integer(), 2, 2)`. |
| `jw::schema::map(value)` | `{"type": "object", "additionalProperties": value}` |
| `jw::schema::enumeration(names)` | `{"type": "string", "enum": [...]}` |
| `jw::schema::any_of(...)` | `{"anyOf": [...]}` |
| `jw::schema::one_of(...)` | `{"oneOf": [...]}` |
| `jw::schema::all_of(...)` | `{"allOf": [...]}` |
| `jw::schema::nullable(schema)` | `anyOf` of that schema and `{"type": "null"}` |
| `jw::schema::required(name, schema)` | A property of `object`. The name is listed in `required`. |
| `jw::schema::optional(name, schema)` | A property of `object`. The name is left out of `required`. It does not allow null; wrap the field schema in `nullable` for that. |
| `jw::schema::object(fields)` | `{"type": "object", "properties": {...}}`, plus `required` when any field is required. |
| `jw::schema::ref(name)` | `{"$ref": "#/$defs/name"}`. `ref("Node")` is `#/$defs/Node`. `~` and `/` in the name are escaped only inside the pointer. |
| `jw::schema::ref(name, origin)` | `{"$ref": "origin#/$defs/name"}`. `ref("Node", "tree.json")` is `tree.json#/$defs/Node`. `origin` is the document URI without a fragment. |
| `jw::schema::defs(schema, entries)` | The schema plus `$defs`. |
| `jw::schema::of<T>()` | The schema of a registered type. Only the outermost call sets `$schema`. Inside `Converter<T>::schema()`, call `of<T>()` for another registered type. |
| `jw::schema::optional_of<T>()` | The same schema as `of<T>()`, with every object property left out of `required`, including nested objects and `$defs`. Variant tag and key names stay required. Field types and tuple `minItems` stay the same. |

### Partial override

`jw::override_from_json(data, value)` updates an existing value. Omitted fields and elements stay as they are. A new object key, a new `std::vector` or `std::set` element, `$replace: true`, or a variant whose alternative changes is read with `from_json`, so every required field must be present.

On an object, `{"$replace": true, ...}` replaces the value after the `$replace` key is removed. On an array, `{"$replace": true, "$value": [...]}` replaces it from `$value`. `$replace` must be JSON `true`.

JSON null clears an optional, a map entry, or a `std::vector<std::pair>` entry. On a `std::vector` or a `std::set`, null removes the element at that original index. A null past the original end does nothing. A `std::set` is ordered again afterward, and two equivalent elements throw `jw::type_error`. On a `std::array` or a `JW_JSON_ARRAY` tuple, null is decoded with `from_json` and the slot stays.

A custom `jw::Converter` implements `static void override_decode(T& data, const Value& value)`.

<details>
<summary>Override examples</summary>

```cpp
struct Address { std::string city; int zip; };
JW_JSON_OBJECT(Address, city, zip)

struct Person {
    std::string name;
    int age;
    std::optional<Address> home;
};
JW_JSON_OBJECT(Person, name, age, home)

struct LabeledAddress : Address { std::string label; };
JW_JSON_OBJECT_DERIVED(LabeledAddress, Address, label)

struct Point { int x; std::optional<int> y; std::optional<Address> place; };
JW_JSON_ARRAY(Point, x, y, place)

struct Circle { double radius; };
struct Rect { double w; double h; };
JW_JSON_OBJECT(Circle, radius)
JW_JSON_OBJECT(Rect, w, h)
using Shape = std::variant<Circle, Rect>;
JW_JSON_VARIANT_TAG(Shape, type, circle, rect)
using ShapeKey = std::variant<Circle, Rect>;
JW_JSON_VARIANT_KEY(ShapeKey, circle, rect)
```

The custom-point rows use the `[x, y]` converter above, not this tuple `Point`.

| Case | Data | Patch | Result |
| --- | --- | --- | --- |
| Object, provided fields only | `{"name":"Ada","age":30,"home":{"city":"Singapore","zip":1}}` | `{"age":31,"home":{"city":"Tokyo"}}` | `{"name":"Ada","age":31,"home":{"city":"Tokyo","zip":1}}` |
| Object, unknown key | `{"name":"Ada","age":30,"home":{"city":"Singapore","zip":1}}` | `{"extra":true,"age":31}` | `{"name":"Ada","age":31,"home":{"city":"Singapore","zip":1}}` |
| Derived object | `{"city":"Singapore","zip":1,"label":"home"}` | `{"zip":9}` | `{"city":"Singapore","zip":9,"label":"home"}` |
| Optional omitted | `{"name":"Ada","age":30,"home":{"city":"Singapore","zip":1}}` | `{"name":"Bea"}` | `{"name":"Bea","age":30,"home":{"city":"Singapore","zip":1}}` |
| Optional removed | `{"name":"Ada","age":30,"home":{"city":"Singapore","zip":1}}` | `{"home":null}` | `{"name":"Ada","age":30}` |
| Optional merged | `{"name":"Ada","age":30,"home":{"city":"Singapore","zip":1}}` | `{"home":{"zip":9}}` | `{"name":"Ada","age":30,"home":{"city":"Singapore","zip":9}}` |
| Optional added, incomplete | `{"name":"Ada","age":30}` | `{"home":{"city":"Oslo"}}` | `missing_key` for `zip` |
| Optional added, complete | `{"name":"Ada","age":30}` | `{"home":{"city":"Oslo","zip":3}}` | `{"name":"Ada","age":30,"home":{"city":"Oslo","zip":3}}` |
| Vector, merge and keep the tail | `[{"city":"Singapore","zip":1},{"city":"Tokyo","zip":2}]` | `[{"zip":9}]` | `[{"city":"Singapore","zip":9},{"city":"Tokyo","zip":2}]` |
| Vector, append | `[{"city":"Singapore","zip":1}]` | `[{"city":"Singapore"},{"city":"Oslo","zip":3}]` | `[{"city":"Singapore","zip":1},{"city":"Oslo","zip":3}]` |
| Vector, incomplete append | `[{"city":"Singapore","zip":1}]` | `[{"city":"Singapore"},{"city":"Oslo"}]` | `missing_key` for `zip` |
| Vector, null removes the original index | `[10,20,30]` | `[null,5]` | `[5,30]` |
| Vector, nulls clear existing slots | `[10,20]` | `[null,null]` | `[]` |
| Vector, null past the original end | `[10,20]` | `[10,20,null]` | `[10,20]` |
| Set, merge and keep the tail | `[1,2,3]` | `[9]` | `[2,3,9]` |
| Set, null removes the original index | `[1,2,3]` | `[null,5]` | `[3,5]` |
| Set, append | `[1,2]` | `[1,2,4]` | `[1,2,4]` |
| Set, duplicate | `[1,2,3]` | `[2]` | `type_error` |
| Set `$replace` | `[1,2,3]` | `{"$replace":true,"$value":[3,1]}` | `[1,3]` |
| Set `$replace`, duplicate | `[1,2]` | `{"$replace":true,"$value":[1,1]}` | `type_error` |
| `std::array<int,3>`, keep the tail | `[1,2,3]` | `[9]` | `[9,2,3]` |
| `std::array<int,2>`, too long | `[1,2]` | `[9,8,7]` | `type_error` |
| `std::array<optional<int>,3>`, null | `[1,2,3]` | `[null,9]` | `[null,9,3]` |
| `std::array<int,2>`, null | `[1,2]` | `[null]` | `type_error` |
| Tuple, keep the tail | `[1,2,{"city":"Singapore","zip":1}]` | `[9]` | `[9,2,{"city":"Singapore","zip":1}]` |
| Tuple, null on an optional slot | `[1,2,{"city":"Singapore","zip":1}]` | `[1,null]` | `[1,null,{"city":"Singapore","zip":1}]` |
| Tuple, null on a required slot | `[1,2,{"city":"Singapore","zip":1}]` | `[null]` | `type_error` |
| Tuple, fill an empty optional, incomplete | `[1,null,null]` | `[1,null,{"city":"Oslo"}]` | `missing_key` for `zip` |
| Tuple, fill an empty optional | `[1,null,null]` | `[1,null,{"city":"Oslo","zip":3}]` | `[1,null,{"city":"Oslo","zip":3}]` |
| Map, update an existing value | `{"home":{"city":"Singapore","zip":1},"work":{"city":"Tokyo","zip":2}}` | `{"home":{"zip":9}}` | `{"home":{"city":"Singapore","zip":9},"work":{"city":"Tokyo","zip":2}}` |
| Map, add a key | `{"home":{"city":"Singapore","zip":1},"work":{"city":"Tokyo","zip":2}}` | `{"other":{"city":"Oslo","zip":3}}` | `{"home":{"city":"Singapore","zip":1},"other":{"city":"Oslo","zip":3},"work":{"city":"Tokyo","zip":2}}` |
| Map, add a key, incomplete | `{"home":{"city":"Singapore","zip":1},"work":{"city":"Tokyo","zip":2}}` | `{"other":{"city":"Oslo"}}` | `missing_key` for `zip` |
| Map, null removes a key | `{"home":{"city":"Singapore","zip":1},"work":{"city":"Tokyo","zip":2}}` | `{"work":null}` | `{"home":{"city":"Singapore","zip":1}}` |
| Pairs, update, remove, and append | `{"b":{"city":"Singapore","zip":1},"a":{"city":"Tokyo","zip":2}}` | `{"b":{"zip":9},"a":null,"c":{"city":"Oslo","zip":3}}` | `{"b":{"city":"Singapore","zip":9},"c":{"city":"Oslo","zip":3}}` |
| Scalar | `30` | `31` | `31` |
| Enum | `"Ok"` | `"Error"` | `"Error"` |
| `Value` | `{"a":1}` | `{"b":2}` | `{"b":2}` |
| Tag variant, same alternative | `{"type":"circle","radius":1.5}` | `{"radius":2}` | `{"type":"circle","radius":2}` |
| Tag variant, type change, incomplete | `{"type":"circle","radius":1.5}` | `{"type":"rect","w":2}` | `missing_key` for `h` |
| Tag variant, type change | `{"type":"circle","radius":1.5}` | `{"type":"rect","w":2,"h":3}` | `{"type":"rect","w":2,"h":3}` |
| Key variant, same alternative | `{"circle":{"radius":1.5}}` | `{"circle":{"radius":2}}` | `{"circle":{"radius":2}}` |
| Key variant, type change, incomplete | `{"circle":{"radius":1.5}}` | `{"rect":{"w":2}}` | `missing_key` for `h` |
| Key variant, type change | `{"circle":{"radius":1.5}}` | `{"rect":{"w":2,"h":3}}` | `{"rect":{"w":2,"h":3}}` |
| Key variant, two keys | `{"circle":{"radius":1.5}}` | `{"circle":{"radius":2},"rect":{"w":1,"h":1}}` | `type_error` |
| Object `$replace` | `{"city":"Singapore","zip":1}` | `{"$replace":true,"city":"Tokyo","zip":9}` | `{"city":"Tokyo","zip":9}` |
| Object `$replace`, missing a required field | `{"city":"Singapore","zip":1}` | `{"$replace":true,"city":"Tokyo"}` | `missing_key` for `zip` |
| Array `$replace` | `[{"city":"Singapore","zip":1},{"city":"Tokyo","zip":2}]` | `{"$replace":true,"$value":[{"city":"Oslo","zip":3}]}` | `[{"city":"Oslo","zip":3}]` |
| Array `$replace`, missing `$value` | `[{"city":"Singapore","zip":1},{"city":"Tokyo","zip":2}]` | `{"$replace":true}` | `missing_key` for `$value` |
| `$replace` not true | `{"city":"Singapore","zip":1}` | `{"$replace":false,"city":"Tokyo","zip":1}` | `type_error` |
| Custom point `[x,y]`, partial | `[1,2]` | `[9]` | `[9,2]` |
| Custom point `[x,y]`, `$replace` | `[1,2]` | `{"$replace":true,"$value":[3,4]}` | `[3,4]` |

</details>

### Errors and yyjson handles

`jw::parse_error`, `jw::type_error`, and `jw::missing_key` derive from `jw::error`. Number conversions throw `std::out_of_range` when the value does not fit. NaN and infinity cannot be encoded.

`mut_val()` and `mut_doc()` return the `yyjson_mut_val*` and `yyjson_mut_doc*` owned by the value. Do not free them.

## License

MIT License. See [LICENSE file](LICENSE).  
Please refer me with:

    Copyright (c) Nicolas VENTER. All rights reserved.
