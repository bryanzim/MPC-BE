/*
 * (C) 2020-2026 see Authors.txt
 *
 * This file is part of MPC-BE.
 *
 * MPC-BE is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * MPC-BE is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#pragma once

#include "DSUtil/text.h"

#include "ExtLib/simdjson/include/simdjson.h"

#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <type_traits>

struct JsonMember;

class JsonNode
{
public:
	explicit JsonNode() noexcept = default;

	explicit JsonNode(const simdjson::dom::element element) noexcept
		: m_element(element)
		, m_valid(true)
	{
	}

	[[nodiscard]] explicit operator bool() const noexcept
	{
		return m_valid;
	}

	[[nodiscard]] bool IsNull() const noexcept
	{
		return !m_valid || m_element.is_null();
	}

	[[nodiscard]] bool IsObject() const noexcept
	{
		return m_valid && m_element.is_object();
	}

	[[nodiscard]] bool IsArray() const noexcept
	{
		return m_valid && m_element.is_array();
	}

	[[nodiscard]] bool IsString() const noexcept
	{
		return m_valid && m_element.is_string();
	}

	[[nodiscard]] const char* GetString() const noexcept
	{
		const char* text{ nullptr };
		if (!m_valid || m_element.get_c_str().get(text)) {
			return "";
		}
		return text;
	}

	[[nodiscard]] simdjson::dom::element Element() const noexcept { return m_element; }

	[[nodiscard]] JsonNode operator[](const std::size_t index) const noexcept
	{
		simdjson::dom::array array;
		if (!m_valid || m_element.get_array().get(array) || (index >= array.size())) {
			return JsonNode();
		}
		simdjson::dom::element element;
		if (array.at(index).get(element)) {
			return JsonNode();
		}
		return JsonNode{ element };
	}

	class ArrayIterator
	{
	public:
		using iterator_category = std::forward_iterator_tag;
		using value_type = JsonNode;
		using difference_type = std::ptrdiff_t;
		using pointer = void;
		using reference = JsonNode;

		explicit ArrayIterator()noexcept = default;

		explicit ArrayIterator(const simdjson::dom::array::iterator iterator) noexcept
			: m_iterator(iterator)
		{
		}

		[[nodiscard]] JsonNode operator*() const noexcept
		{
			return JsonNode{ *m_iterator };
		}

		ArrayIterator& operator++() noexcept
		{
			++m_iterator;
			return *this;
		}

		[[nodiscard]] bool operator!=(const ArrayIterator& other) const noexcept
		{
			return m_iterator != other.m_iterator;
		}

		[[nodiscard]] bool operator==(const ArrayIterator& other) const noexcept
		{
			return m_iterator == other.m_iterator;
		}

	private:
		simdjson::dom::array::iterator m_iterator{};
	};

	class ArrayRange
	{
	public:
		explicit ArrayRange() noexcept = default;

		explicit ArrayRange(const simdjson::dom::array array) noexcept
			: m_array(array)
			, m_valid(true)
		{
		}

		[[nodiscard]] ArrayIterator begin() const noexcept
		{
			return m_valid ? ArrayIterator{ m_array.begin() } : ArrayIterator{};
		}

		[[nodiscard]] ArrayIterator end() const noexcept
		{
			return m_valid ? ArrayIterator{ m_array.end() } : ArrayIterator{};
		}

	private:
		simdjson::dom::array m_array{};
		bool m_valid{ false };
	};

	[[nodiscard]] ArrayRange GetArray() const noexcept
	{
		simdjson::dom::array array;
		if (!m_valid || m_element.get_array().get(array)) {
			return ArrayRange();
		}
		return ArrayRange{ array };
	}

	class ObjectIterator
	{
	public:
		using iterator_category = std::forward_iterator_tag;
		using difference_type = std::ptrdiff_t;
		using pointer = void;

		explicit ObjectIterator()noexcept = default;

		explicit ObjectIterator(const simdjson::dom::object::iterator iterator) noexcept
			: m_iterator(iterator)
		{
		}

		[[nodiscard]] JsonMember operator*() const;

		ObjectIterator& operator++() noexcept
		{
			++m_iterator;
			return *this;
		}

		[[nodiscard]] bool operator!=(const ObjectIterator& other) const noexcept
		{
			return m_iterator != other.m_iterator;
		}

		[[nodiscard]] bool operator==(const ObjectIterator& other) const noexcept
		{
			return m_iterator == other.m_iterator;
		}

	private:
		simdjson::dom::object::iterator m_iterator{};
	};

	class ObjectRange
	{
	public:
		explicit ObjectRange() noexcept = default;

		explicit ObjectRange(const simdjson::dom::object object) noexcept
			: m_object(object)
			, m_valid(true)
		{
		}

		[[nodiscard]] ObjectIterator begin() const noexcept
		{
			return m_valid ? ObjectIterator{ m_object.begin() } : ObjectIterator{};
		}

		[[nodiscard]] ObjectIterator end() const noexcept
		{
			return m_valid ? ObjectIterator{ m_object.end() } : ObjectIterator{};
		}

	private:
		simdjson::dom::object m_object{};
		bool m_valid{ false };
	};

	[[nodiscard]] ObjectRange GetObj() const noexcept
	{
		simdjson::dom::object object;
		if (!m_valid || m_element.get_object().get(object)) {
			return ObjectRange();
		}
		return ObjectRange{ object };
	}

private:
	simdjson::dom::element m_element{};
	bool m_valid{ false };
};

struct JsonMember
{
	CStringA name;
	JsonNode value;
};

inline JsonMember JsonNode::ObjectIterator::operator*() const
{
	JsonMember member;
	member.name = m_iterator.key_c_str();
	member.value = JsonNode{ m_iterator.value() };
	return member;
}

class JsonRef
{
public:
	explicit JsonRef() noexcept = default;

	explicit JsonRef(const JsonNode node) noexcept
		: m_node(node)
	{
	}

	[[nodiscard]] explicit operator bool() const noexcept
	{
		return static_cast<bool>(m_node);
	}

	[[nodiscard]] const JsonNode& operator*() const noexcept
	{
		return m_node;
	}

	[[nodiscard]] const JsonNode* operator->() const noexcept
	{
		return &m_node;
	}

private:
	JsonNode m_node;
};

struct JsonParseResult
{
	bool error{ true };

	[[nodiscard]] constexpr bool HasParseError() const noexcept { return error; }
};

class JsonDocument
{
public:
	explicit JsonDocument() noexcept = default;

	JsonDocument(const JsonDocument&) = delete;
	JsonDocument& operator=(const JsonDocument&) = delete;

	[[nodiscard]] JsonParseResult Parse(const char* const json){
		if (json == nullptr) {
			m_parsed = false;
			return JsonParseResult{ true };
		}
		return Parse(json, std::strlen(json));
	}

	[[nodiscard]] JsonParseResult Parse(const char* const json, const int length){
		if ((json == nullptr) || (length < 0)) {
			m_parsed = false;
			return JsonParseResult{ true };
		}
		return Parse(json, static_cast<std::size_t>(length));
	}

	[[nodiscard]] JsonParseResult Parse(const char* const json, const std::size_t length){
		m_parsed = false;
		m_root = std::remove_reference_t<decltype(m_root)>{};
		if (json == nullptr) {
			return JsonParseResult{ true };
		}

		simdjson::dom::element element;
		if (m_parser.parse(json, length).get(element)) {
			return JsonParseResult{ true };
		}

		m_root = JsonNode{ element };
		m_parsed = true;
		return JsonParseResult{ false };
	}

	[[nodiscard]] bool IsNull() const noexcept
	{
		return !m_parsed || m_root.IsNull();
	}

	[[nodiscard]] JsonNode Root() const noexcept { return m_root; }

	[[nodiscard]] operator JsonNode() const noexcept { return m_root; }

private:
	simdjson::dom::parser m_parser;
	JsonNode m_root;
	bool m_parsed{ false };
};

[[nodiscard]] inline bool JsonHasMember(const JsonNode& jsonValue, const char* const name) noexcept
{
	simdjson::dom::object object;
	if (!jsonValue || jsonValue.Element().get_object().get(object)) {
		return false;
	}
	simdjson::dom::element element;
	return !object.at_key(name).get(element);
}

template <typename T>
[[nodiscard]] inline bool getJsonValue(const JsonNode& jsonValue, const char* const name, T& value){
	simdjson::dom::object object;
	if (!jsonValue || jsonValue.Element().get_object().get(object)) {
		return false;
	}

	simdjson::dom::element element;
	if (object.at_key(name).get(element)) {
		return false;
	}

	if constexpr (std::is_same_v<T, int>) {
		const simdjson::dom::element_type type{ element.type() };
		if (type == simdjson::dom::element_type::INT64) {
			std::int64_t number{ 0 };
			if (element.get_int64().get(number)) {
				return false;
			}
			if ((number < static_cast<std::int64_t>(INT_MIN)) || (number > static_cast<std::int64_t>(INT_MAX))) {
				return false;
			}
			value = static_cast<int>(number);
			return true;
		}
		if (type == simdjson::dom::element_type::UINT64) {
			std::uint64_t number{ 0U };
			if (element.get_uint64().get(number) || (number > static_cast<std::uint64_t>(INT_MAX))) {
				return false;
			}
			value = static_cast<int>(number);
			return true;
		}
	} else if constexpr (std::is_same_v<T, float>) {
		if (element.type() == simdjson::dom::element_type::DOUBLE) {
			double number{ 0.0 };
			if (element.get_double().get(number)) {
				return false;
			}
			if ((number >= -3.4028234e38) && (number <= 3.4028234e38)) {
				value = static_cast<float>(number);
				return true;
			}
		}
	} else if constexpr (std::is_same_v<T, bool>) {
		if (element.is_bool()) {
			bool flag{ false };
			if (element.get_bool().get(flag)) {
				return false;
			}
			value = flag;
			return true;
		}
	} else if constexpr (std::is_same_v<T, CStringA>) {
		if (element.is_string()) {
			const char* text{ nullptr };
			if (element.get_c_str().get(text)) {
				return false;
			}
			value = text;
			return true;
		}
	} else if constexpr (std::is_same_v<T, CStringW>) {
		if (element.is_string()) {
			const char* text{ nullptr };
			if (element.get_c_str().get(text)) {
				return false;
			}
			value = UTF8ToWStr(text);
			return true;
		}
	}

	return false;
}

[[nodiscard]] inline JsonRef GetJsonObject(const JsonNode& jsonValue, const char* const name) noexcept
{
	simdjson::dom::object object;
	if (!jsonValue || jsonValue.Element().get_object().get(object)) {
		return JsonRef();
	}

	simdjson::dom::element element;
	if (object.at_key(name).get(element) || !element.is_object()) {
		return JsonRef();
	}
	return JsonRef{ JsonNode{ element } };
}

[[nodiscard]] inline JsonRef GetJsonArray(const JsonNode& jsonValue, const char* const name) noexcept
{
	simdjson::dom::object object;
	if (!jsonValue || jsonValue.Element().get_object().get(object)) {
		return JsonRef();
	}

	simdjson::dom::element element;
	simdjson::dom::array array;
	if (object.at_key(name).get(element) || element.get_array().get(array) || (array.size() == 0U)) {
		return JsonRef();
	}
	return JsonRef{ JsonNode{ element } };
}

[[nodiscard]] inline JsonRef GetValueByPointer(const JsonNode& jsonValue, const char* const pointer) noexcept
{
	if (!jsonValue || (pointer == nullptr)) {
		return JsonRef();
	}

	simdjson::dom::element element;
	if (jsonValue.Element().at_pointer(pointer).get(element)) {
		return JsonRef();
	}
	return JsonRef{ JsonNode{ element } };
}

inline void ApplyIcyJsonTitle(CStringW& title) {
	const CStringA utf8{ WStrToUTF8(title) };
	JsonDocument document;
	if (document.Parse(utf8.GetString(), utf8.GetLength()).HasParseError()) {
		return;
	}

	CStringW value;
	if (getJsonValue(document, "t", value)) {
		title = value;
	} else if (getJsonValue(document, "title", value)) {
		title = value;
	} else if (JsonHasMember(document, "status")) {
		title.Empty();
	}
}
