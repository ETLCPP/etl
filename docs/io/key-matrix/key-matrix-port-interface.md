---
title: "Key matrix port interface"
weight: 3
---

{{< callout type="info">}}
  Header: `key_matrix.h`  
  Since: `20.50.0`  
{{< /callout >}}

## Key matrix port interface
The key matrix interfaces with the hardware through a supplied port object.
It must supply three member functions.
The key matrix expects inactive keys to return `0` and active keys `1`.
If your key matrix hardware is 'active low' then invert the polarity of the bits in these functions.  

This interface type is passed to `etl::key_matrix` as the `TMatrix_Port` template parameter.  

### key_matrix_write(write_index_type)
```cpp
void key_matrix_write(write_index_type index)
```
Selects the matrix write line.  
For `N` write lines the range is `[0, N)`.

### key_matrix_read()
```cpp
read_type key_matrix_read() const
```
Reads the read lines and returns their value.  
For `N` read lines the value will be in the range [0, 2<sup>N-1</sup>]

### key_matrix_settle()
```cpp
void key_matrix_settle()
```
Implement a delay to allow the write lines to settle, if required.  
Called between each write line scan in `etl::key_matrix::scan()`.
