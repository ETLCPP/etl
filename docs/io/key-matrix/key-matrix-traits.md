---
title: "key_matrix_traits"
weight: 2
---

{{< callout type="info">}}
  Header: `key_matrix.h`  
  Since: `20.50.0`  
{{< /callout >}}


## key_matrix_traits

This class defines the types, constants, and basic information related to the size of the key matrix.

```cpp
template <size_t N_Read, size_t N_Write>
struct key_matrix_traits
```
**Description**  
Defines the traits dependent on `N_Read` and `N_Write`.

### Types

| Type              | Description                                                          |
|-------------------|----------------------------------------------------------------------|
|`read_type`        | The type that holds the value read from the key matrix.              |
|`write_index_type` | The type that holds a write index that selects the active write line.|
|`key_type`         | The type that holds a key value.                                     |
|`key_state`        | The type defines the states for key in the key matrix.               |
|`key_state_type`   | The type that holds the state of a key in the key matrix.            |
|`key_event`        | The key event that is generated when a key changes state.            |

### Max_Key

```cpp
static ETL_CONSTANT key_type Max_Key
```
**Description**  
The maximum valid key code.  
Equals `(N_Read * N_Write) - 1`.
The range of supported keys is `[0, Max_Key]`.

### write_size()
```cpp
static ETL_CONSTEXPR size_t write_size()
```
**Description**  
Returns `N_Write`.

### read_size()
```cpp
static ETL_CONSTEXPR size_t read_size()
```
**Description**  
Returns `N_Read`.  

### matrix_size()
```cpp
static ETL_CONSTEXPR size_t matrix_size()
```
**Description**  
Returns `N_Read * N_Write`.

### max_key()
```cpp
static ETL_CONSTEXPR size_t max_key()
```
**Description**  
Returns the maximum key ID that can be used with this key matrix (`Max_Key`).  
The range of supported keys is `[0, max_key()]`.

## key_state
An enumeration of the states of a key in the key matrix.  
A nested class of `etl::key_matrix_traits`.

```cpp
class key_state;
```

### States
```cpp
Invalid
Off
Pressed
Held
Repeating
```

---

Defines `type` as the type that can hold a key state value.

## key_event
A key event that is pushed into the key event queue when a key changes state.  
A nested class of `etl::key_matrix_traits`.

```cpp
struct key_event
```

### key
```cpp
key_type  key;
```
The key code of the key that has changed state.

### state
```cpp
key_state_type state;
```
The state of the key.

### key_event()
```cpp
ETL_CONSTEXPR key_event()
```
**Description**  
Default constructor.

### key_event(key_type, key_state_type)
```cpp
ETL_CONSTEXPR key_event(key_type k, key_state_type s)
```
**Description**  
Construct from arguments.  

### invalid_key_event()
```cpp
static ETL_CONSTEXPR key_event invalid_key_event()
```
**Description**  
Returns an invalid key event with `key` = `0` and `state` = `Invalid`.  

### operator==
```cpp
friend ETL_CONSTEXPR bool operator==(const key_event& lhs, const key_event& rhs)
```
**Description**  
Equality operator.  

### operator!=
```cpp
friend ETL_CONSTEXPR bool operator!=(const key_event& lhs, const key_event& rhs)
```
**Description**  
Inequality operator.  
