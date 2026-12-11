---
title: "unordered_set"
---

{{< callout type="info">}}
  Header: `unordered_set.h`
  Similar to: `std::unordered_set`
{{< /callout >}}

A fixed capacity unordered set.

```cpp
template <typename TKey,
          const size_t MAX_SIZE,
          size_t MAX_BUCKETS = MAX_SIZE,
          typename THash = etl::hash<TKey>,
          typename TKeyEqual = etl::equal_to<TKey>>
class unordered_set
```

## Modifiers

```cpp
pair<iterator, bool> insert(const_reference value)
pair<iterator, bool> insert(rvalue_reference value)
iterator insert(const_iterator position, const_reference value)
iterator insert(const_iterator position, rvalue_reference value)
```
**Description**
Inserts `value` if no equivalent value is already present. The returned pair contains an iterator to the inserted or existing value, and a boolean that is `true` only when insertion took place. The position hint overloads return an iterator to the inserted or existing value.
If the set is full and the value is not already present, the operation emits an `etl::unordered_set_full` error when asserts or exceptions are enabled. Otherwise, undefined behaviour occurs.

---

```cpp
template <typename... Args>
pair<iterator, bool> emplace(Args&&... args)
```
**Description**
Constructs a value from `args` and inserts it if no equivalent value is already present. The returned pair contains an iterator to the inserted or existing value, and a boolean that is `true` only when insertion took place.
If the set is full and the value is not already present, the operation emits an `etl::unordered_set_full` error when asserts or exceptions are enabled. Otherwise, undefined behaviour occurs. When full, this overload constructs a temporary value to obtain its hash and key before deciding whether to insert or report that the set is full.
