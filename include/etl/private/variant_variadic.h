///\file

/******************************************************************************
The MIT License(MIT)

Embedded Template Library.
https://github.com/ETLCPP/etl
https://www.etlcpp.com

Copyright(c) 2021 jwellbelove, Robin S�derholm

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files(the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and / or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions :

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
******************************************************************************/

#include "../platform.h"
#include "../alignment.h"
#include "../compare.h"
#include "../error_handler.h"
#include "../exception.h"
#include "../initializer_list.h"
#include "../integral_limits.h"
#include "../largest.h"
#include "../memory.h"
#include "../monostate.h"
#include "../nth_type.h"
#include "../placement_new.h"
#include "../smallest.h"
#include "../static_assert.h"
#include "../type_list.h"
#include "../type_traits.h"
#include "../utility.h"
#include "../visitor.h"

#include <stdint.h>
#include <string.h>

#if defined(ETL_COMPILER_KEIL)
  #pragma diag_suppress 940
  #pragma diag_suppress 111
#endif

#if ETL_CPP11_NOT_SUPPORTED
  #if !defined(ETL_IN_UNIT_TEST)
    #error NOT SUPPORTED FOR C++03 OR BELOW
  #endif
#else
//*****************************************************************************
///\defgroup variant variant
/// A class that can contain one a several specified types in a type safe manner.
///\ingroup containers
//*****************************************************************************

namespace etl
{
  namespace private_variant
  {
    //*******************************************
    /// Tag for constructing a variant with no alternative.
    //*******************************************
    struct valueless_t
    {
      explicit ETL_CONSTEXPR valueless_t() {}
    };

    //*******************************************
    /// Switch-based dispatch for destroy/copy/move.
    /// Replaces the per-instance function pointer with
    /// an inline if-else chain the compiler can optimise
    /// into a switch / jump-table, enabling inlining and
    /// dead-code elimination.
    //*******************************************
    template <size_t Index, typename... TTypes>
    struct variant_operations;

    // Base case: no types left.
    template <size_t Index>
    struct variant_operations<Index>
    {
      static void destroy(char*, size_t) {}
      static void copy(char*, const char*, size_t) {}
      static void move(char*, const char*, size_t) {}
      static void copy_assign_or_construct(char*, const char*, size_t, bool) {}
      static void move_assign_or_construct(char*, const char*, size_t, bool) {}
    };

    // Recursive case.
    template <size_t Index, typename THead, typename... TRest>
    struct variant_operations<Index, THead, TRest...>
    {
  #include "diagnostic_uninitialized_push.h"
      //*************************************************************************
      // destroy
      //
      // GCC can emit a false positive -Wmaybe-uninitialized when this is inlined
      // into a variant destructor at high optimisation levels, as it cannot
      // prove that the branch for an inactive alternative is never taken.
      // The alternative identified by type_id is always fully constructed.
      //*************************************************************************
      static void destroy(char* data, size_t type_id)
      {
        if (type_id == Index)
        {
          reinterpret_cast<const THead*>(data)->~THead();
        }
        else
        {
          variant_operations<Index + 1, TRest...>::destroy(data, type_id);
        }
      }
  #include "diagnostic_pop.h"

      static void copy(char* dst, const char* src, size_t type_id)
      {
        if (type_id == Index)
        {
          copy_impl(dst, src, etl::integral_constant<bool, etl::is_copy_constructible<THead>::value>{});
        }
        else
        {
          variant_operations<Index + 1, TRest...>::copy(dst, src, type_id);
        }
      }

      static void move(char* dst, const char* src, size_t type_id)
      {
        if (type_id == Index)
        {
          move_impl(dst, src, etl::integral_constant<bool, etl::is_move_constructible<THead>::value>{});
        }
        else
        {
          variant_operations<Index + 1, TRest...>::move(dst, src, type_id);
        }
      }

      //*************************************************************************
      // copy_assign_or_construct / move_assign_or_construct
      //
      // One dispatch on the source alternative serves both halves of variant
      // assignment: the alternative is assigned when the destination already
      // holds it, otherwise it is constructed into storage the caller has
      // already emptied. Sharing the dispatch keeps variant assignment small.
      //*************************************************************************
      static void copy_assign_or_construct(char* dst, const char* src, size_t type_id, bool construct)
      {
        if (type_id == Index)
        {
          if (construct)
          {
            copy_impl(dst, src, etl::integral_constant<bool, etl::is_copy_constructible<THead>::value>{});
          }
          else
          {
            copy_assign_impl(dst, src, etl::integral_constant<bool, etl::is_copy_assignable<THead>::value>{});
          }
        }
        else
        {
          variant_operations<Index + 1, TRest...>::copy_assign_or_construct(dst, src, type_id, construct);
        }
      }

      static void move_assign_or_construct(char* dst, const char* src, size_t type_id, bool construct)
      {
        if (type_id == Index)
        {
          if (construct)
          {
            move_impl(dst, src, etl::integral_constant<bool, etl::is_move_constructible<THead>::value>{});
          }
          else
          {
            move_assign_impl(dst, src, etl::integral_constant<bool, etl::is_move_assignable<THead>::value>{});
          }
        }
        else
        {
          variant_operations<Index + 1, TRest...>::move_assign_or_construct(dst, src, type_id, construct);
        }
      }

    private:

  #include "diagnostic_uninitialized_push.h"
      //*************************************************************************
      // The *_impl functions below read the alternative identified by type_id,
      // which is always fully constructed. GCC can emit a false positive
      // -Wmaybe-uninitialized when these are inlined at high optimisation
      // levels, as it cannot prove that the branch for an inactive alternative
      // is never taken.
      //*************************************************************************
      static void copy_impl(char* dst, const char* src, etl::true_type)
      {
        ::new (dst) THead(*reinterpret_cast<const THead*>(src));
      }

      static void copy_impl(char*, const char*, etl::false_type) {}

      static void move_impl(char* dst, const char* src, etl::true_type)
      {
        ::new (dst) THead(etl::move(*reinterpret_cast<THead*>(const_cast<char*>(src))));
      }

      static void move_impl(char*, const char*, etl::false_type) {}

      static void copy_assign_impl(char* dst, const char* src, etl::true_type)
      {
        *reinterpret_cast<THead*>(dst) = *reinterpret_cast<const THead*>(src);
      }

      static void copy_assign_impl(char*, const char*, etl::false_type) {}

      static void move_assign_impl(char* dst, const char* src, etl::true_type)
      {
        *reinterpret_cast<THead*>(dst) = etl::move(*reinterpret_cast<THead*>(const_cast<char*>(src)));
      }

      static void move_assign_impl(char*, const char*, etl::false_type) {}
  #include "diagnostic_pop.h"
    };

    //*******************************************
    /// Trait: are all types trivially destructible?
    //*******************************************
    template <typename... TTypes>
    struct are_all_trivially_destructible : etl::conjunction<etl::is_trivially_destructible<TTypes>...>
    {
    };

    //*******************************************
    /// Recursive variadic union for constexpr-friendly storage.
    /// Used when all variant types are trivially destructible.
    //*******************************************
    template <typename... TTypes>
    union variadic_union;

    /// Base case: empty union.
    template <>
    union variadic_union<>
    {
      constexpr variadic_union() ETL_NOEXCEPT {}
    };

    /// Recursive case: union of head type and tail union.
    template <typename THead, typename... TRest>
    union variadic_union<THead, TRest...>
    {
      THead                    head;
      variadic_union<TRest...> tail;

      constexpr variadic_union() ETL_NOEXCEPT
        : tail()
      {
      }

      // Constructor for head element (index 0).
      template <typename T>
      constexpr variadic_union(etl::in_place_index_t<0>, T&& value)
        : head(etl::forward<T>(value))
      {
      }

      // Constructor for tail elements (index > 0).
      template <size_t Index, typename T>
      constexpr variadic_union(etl::in_place_index_t<Index>, T&& value)
        : tail(etl::in_place_index_t<Index - 1>{}, etl::forward<T>(value))
      {
      }
    };

    //****************************************************************************************************
    /// Helpers for selecting the best conversion candidate for variant value construction.
    /// Only implicit conversions that do not involve narrowing are considered.
    //****************************************************************************************************
    // Used to check for valid conversion that don't include narrowing as array copy-list-initialization excludes narrowing conversions.
    template <typename T>
    struct conversion_array
    {
      T value[1];
    };

    // Create a candidate function accepting TAlternative provided it can be constructed from T without narrowing conversions. When the conversion
    // is valid, the function returns an integral constant representing the index of the alternative type in the variant's type list.
    template <typename T, size_t Index, typename TAlternative, typename = void>
    struct conversion_candidate
    {
      static void select();
    };

    template <typename T, size_t Index, typename TAlternative>
    struct conversion_candidate<T, Index, TAlternative, etl::void_t<decltype(conversion_array<TAlternative>{{etl::declval<T>()}})> >
    {
      static etl::integral_constant<size_t, Index> select(TAlternative);
    };

    // Build all conversion overloads for a given type T across the list of alternative types.
    template <typename T, size_t Index, typename... TTypes>
    struct conversion_overloads_impl;

    template <typename T, size_t Index>
    struct conversion_overloads_impl<T, Index>
    {
      static void select();
    };

    template <typename T, size_t Index, typename THead, typename... TRest>
    struct conversion_overloads_impl<T, Index, THead, TRest...>
      : conversion_candidate<T, Index, THead>
      , conversion_overloads_impl<T, Index + 1U, TRest...>
    {
      using conversion_candidate<T, Index, THead>::select;
      using conversion_overloads_impl<T, Index + 1U, TRest...>::select;
    };

    template <typename T, typename... TTypes>
    using conversion_overloads = conversion_overloads_impl<T, 0U, TTypes...>;

    // Select the best alternative type for a given type T.
    template <typename T, typename... TTypes>
    using select_alternative_index = decltype(conversion_overloads<T, TTypes...>::select(etl::declval<T>()));

    //*************************************************************************
    /// Helpers for identifying in-place tags.
    //*************************************************************************
    template <typename T>
    struct is_in_place_tag : etl::false_type
    {
    };

    template <typename T>
    struct is_in_place_tag<etl::in_place_type_t<T> > : etl::true_type
    {
    };

    template <size_t Index>
    struct is_in_place_tag<etl::in_place_index_t<Index> > : etl::true_type
    {
    };

    //*******************************************
    /// Constexpr get by index from variadic_union.
    //*******************************************
    // Non-const lvalue reference
    template <size_t Index, typename THead, typename... TRest>
    ETL_CONSTEXPR14 typename etl::enable_if_t<(Index == 0), THead&> variadic_union_get(variadic_union<THead, TRest...>& u) ETL_NOEXCEPT
    {
      return u.head;
    }

    template <size_t Index, typename THead, typename... TRest>
    ETL_CONSTEXPR14 typename etl::enable_if_t<(Index != 0), etl::nth_type_t<Index, THead, TRest...>&>
      variadic_union_get(variadic_union<THead, TRest...>& u) ETL_NOEXCEPT
    {
      return variadic_union_get<Index - 1>(u.tail);
    }

    // Const lvalue reference
    template <size_t Index, typename THead, typename... TRest>
    constexpr typename etl::enable_if_t<(Index == 0), const THead&> variadic_union_get(const variadic_union<THead, TRest...>& u) ETL_NOEXCEPT
    {
      return u.head;
    }

    template <size_t Index, typename THead, typename... TRest>
    constexpr typename etl::enable_if_t<(Index != 0), const etl::nth_type_t<Index, THead, TRest...>&>
      variadic_union_get(const variadic_union<THead, TRest...>& u) ETL_NOEXCEPT
    {
      return variadic_union_get<Index - 1>(u.tail);
    }

    // Rvalue reference
    template <size_t Index, typename THead, typename... TRest>
    ETL_CONSTEXPR14 typename etl::enable_if_t<(Index == 0), THead&&> variadic_union_get(variadic_union<THead, TRest...>&& u) ETL_NOEXCEPT
    {
      return etl::move(u.head);
    }

    template <size_t Index, typename THead, typename... TRest>
    ETL_CONSTEXPR14 typename etl::enable_if_t<(Index != 0), etl::nth_type_t<Index, THead, TRest...>&&>
      variadic_union_get(variadic_union<THead, TRest...>&& u) ETL_NOEXCEPT
    {
      return variadic_union_get<Index - 1>(etl::move(u.tail));
    }

    // Const rvalue reference
    template <size_t Index, typename THead, typename... TRest>
    constexpr typename etl::enable_if_t<(Index == 0), const THead&&> variadic_union_get(const variadic_union<THead, TRest...>&& u) ETL_NOEXCEPT
    {
      return etl::move(u.head);
    }

    template <size_t Index, typename THead, typename... TRest>
    constexpr typename etl::enable_if_t<(Index != 0), const etl::nth_type_t<Index, THead, TRest...>&&>
      variadic_union_get(const variadic_union<THead, TRest...>&& u) ETL_NOEXCEPT
    {
      return variadic_union_get<Index - 1>(etl::move(u.tail));
    }
  } // namespace private_variant

  /// Definition of variant_npos.
  ETL_INLINE_VAR constexpr size_t variant_npos = etl::integral_limits<size_t>::max;

  //***********************************
  // variant. Forward declaration
  template <typename... TTypes>
  class variant;

  //***************************************************************************
  /// variant_alternative
  //***************************************************************************
  template <size_t Index, typename T>
  struct variant_alternative;

  template <size_t Index, typename... TTypes>
  struct variant_alternative<Index, etl::variant<TTypes...> >
  {
    using type = etl::nth_type_t<Index, TTypes...>;
  };

  template <size_t Index, typename T>
  struct variant_alternative<Index, const T>
  {
    using type = typename variant_alternative<Index, T>::type;
  };

  template <size_t Index, typename T>
  using variant_alternative_t = typename variant_alternative<Index, T>::type;

  //***********************************
  // holds_alternative. Forward declaration
  template <typename T, typename... TTypes>
  ETL_CONSTEXPR14 bool holds_alternative(const etl::variant<TTypes...>& v) ETL_NOEXCEPT;

  //***********************************
  // get. Forward declarations
  template <size_t Index, typename... VTypes>
  ETL_CONSTEXPR14 etl::variant_alternative_t<Index, etl::variant<VTypes...> >& get(etl::variant<VTypes...>& v);

  template <size_t Index, typename... VTypes>
  ETL_CONSTEXPR14 etl::variant_alternative_t<Index, etl::variant<VTypes...> >&& get(etl::variant<VTypes...>&& v);

  template <size_t Index, typename... VTypes>
  ETL_CONSTEXPR14 const etl::variant_alternative_t<Index, const etl::variant<VTypes...> >& get(const etl::variant<VTypes...>& v);

  template <size_t Index, typename... VTypes>
  ETL_CONSTEXPR14 const etl::variant_alternative_t<Index, const etl::variant<VTypes...> >&& get(const etl::variant<VTypes...>&& v);

  template <typename T, typename... VTypes>
  ETL_CONSTEXPR14 T& get(etl::variant<VTypes...>& v);

  template <typename T, typename... VTypes>
  ETL_CONSTEXPR14 T&& get(etl::variant<VTypes...>&& v);

  template <typename T, typename... VTypes>
  ETL_CONSTEXPR14 const T& get(const etl::variant<VTypes...>& v);

  template <typename T, typename... VTypes>
  ETL_CONSTEXPR14 const T&& get(const etl::variant<VTypes...>&& v);

  constexpr bool operator>(etl::monostate, etl::monostate) ETL_NOEXCEPT
  {
    return false;
  }
  constexpr bool operator<(etl::monostate, etl::monostate) ETL_NOEXCEPT
  {
    return false;
  }
  constexpr bool operator!=(etl::monostate, etl::monostate) ETL_NOEXCEPT
  {
    return false;
  }
  constexpr bool operator<=(etl::monostate, etl::monostate) ETL_NOEXCEPT
  {
    return true;
  }
  constexpr bool operator>=(etl::monostate, etl::monostate) ETL_NOEXCEPT
  {
    return true;
  }
  constexpr bool operator==(etl::monostate, etl::monostate) ETL_NOEXCEPT
  {
    return true;
  }
  #if ETL_USING_CPP20 && ETL_USING_STL && !(defined(ETL_DEVELOPMENT_OS_APPLE) && defined(ETL_COMPILER_CLANG))
  constexpr std::strong_ordering operator<=>(monostate, monostate) ETL_NOEXCEPT
  {
    return std::strong_ordering::equal;
  }
  #endif

  #if ETL_NOT_USING_STL
  template <>
  struct is_copy_constructible<etl::monostate> : public etl::true_type
  {
  };

  template <>
  struct is_move_constructible<etl::monostate> : public etl::true_type
  {
  };
  #endif

  //***************************************************************************
  /// Base exception for the variant class.
  ///\ingroup variant
  //***************************************************************************
  class variant_exception : public exception
  {
  public:

    variant_exception(string_type reason_, string_type file_name_, numeric_type line_number_)
      : exception(reason_, file_name_, line_number_)
    {
    }
  };

  //***************************************************************************
  /// 'Unsupported type' exception for the variant class.
  ///\ingroup variant
  //***************************************************************************
  class variant_incorrect_type_exception : public variant_exception
  {
  public:

    variant_incorrect_type_exception(string_type file_name_, numeric_type line_number_)
      : variant_exception(ETL_ERROR_TEXT("variant:unsupported type", ETL_VARIANT_FILE_ID"A"), file_name_, line_number_)
    {
    }
  };

  //***************************************************************************
  /// 'Bad variant access' exception for the variant class.
  ///\ingroup variant
  //***************************************************************************
  class bad_variant_access : public variant_exception
  {
  public:

    bad_variant_access(string_type file_name_, numeric_type line_number_)
      : variant_exception(ETL_ERROR_TEXT("variant:bad variant access", ETL_VARIANT_FILE_ID"B"), file_name_, line_number_)
    {
    }
  };

  namespace private_variant
  {
    //***************************************************************************
    /// variant_base for non-trivially destructible types.
    /// Uses uninitialized_buffer (char array) storage and switch-based
    /// dispatch for copy/move/destroy (no per-instance function pointer).
    //***************************************************************************
    template <bool IsAllTriviallyDestructible, typename... TTypes>
    struct variant_base
    {
      using largest_t               = typename largest_type<TTypes...>::type;
      static const size_t Size      = sizeof(largest_t);
      static const size_t Alignment = etl::largest_alignment<TTypes...>::value;

      // Reserve an additional index value for the valueless state.
      using type_id_t                            = etl::smallest_uint_for_value_t<sizeof...(TTypes)>;
      static constexpr type_id_t Invalid_Type_Id = etl::integral_limits<type_id_t>::max;

      etl::uninitialized_buffer<Size, 1U, Alignment> data;
      type_id_t                                      type_id;

      ETL_CONSTEXPR14 variant_base() noexcept
        : type_id(Invalid_Type_Id)
      {
      }

      ETL_CONSTEXPR14 variant_base(size_t id) noexcept
        : type_id(static_cast<type_id_t>(id))
      {
      }

      variant_base(const variant_base& other) noexcept(etl::conjunction<etl::is_nothrow_copy_constructible<TTypes>...>::value)
        : type_id(other.type_id)
      {
        if (other.type_id != Invalid_Type_Id)
        {
          variant_operations<0, TTypes...>::copy(data, other.data, other.type_id);
        }
      }

      variant_base(variant_base&& other) noexcept(etl::conjunction<etl::is_nothrow_move_constructible<TTypes>...>::value)
        : type_id(other.type_id)
      {
        if (other.type_id != Invalid_Type_Id)
        {
          variant_operations<0, TTypes...>::move(data, other.data, other.type_id);
        }
      }

      variant_base& operator=(const variant_base& other) noexcept(etl::conjunction<etl::is_nothrow_copy_constructible<TTypes>...>::value
                                                                  && etl::conjunction<etl::is_nothrow_copy_assignable<TTypes>...>::value)
      {
        if (this != &other)
        {
          if ((type_id != Invalid_Type_Id) && (type_id != other.type_id))
          {
            variant_operations<0, TTypes...>::destroy(data, type_id);
            type_id = Invalid_Type_Id;
          }

          if (other.type_id != Invalid_Type_Id)
          {
            variant_operations<0, TTypes...>::copy_assign_or_construct(data, other.data, other.type_id, type_id == Invalid_Type_Id);
            type_id = other.type_id;
          }
        }

        return *this;
      }

      variant_base& operator=(variant_base&& other) noexcept(etl::conjunction<etl::is_nothrow_move_constructible<TTypes>...>::value
                                                             && etl::conjunction<etl::is_nothrow_move_assignable<TTypes>...>::value)
      {
        if (this != &other)
        {
          if ((type_id != Invalid_Type_Id) && (type_id != other.type_id))
          {
            variant_operations<0, TTypes...>::destroy(data, type_id);
            type_id = Invalid_Type_Id;
          }

          if (other.type_id != Invalid_Type_Id)
          {
            variant_operations<0, TTypes...>::move_assign_or_construct(data, other.data, other.type_id, type_id == Invalid_Type_Id);
            type_id = other.type_id;
          }
        }

        return *this;
      }

      ~variant_base()
      {
        if (type_id != Invalid_Type_Id)
        {
          variant_operations<0, TTypes...>::destroy(data, type_id);
        }
        type_id = Invalid_Type_Id;
      }
    };

    //*******************************************
    /// Trait: are all types trivially copyable?
    //*******************************************
    template <typename... TTypes>
    struct are_all_trivially_copyable : etl::conjunction<etl::is_trivially_copyable<TTypes>...>
    {
    };

    //***************************************************************************
    /// Storage and copy/move operations used by the trivially destructible
    /// variant_base specialisation.
    /// The general case defines the copy and move operations in terms of the
    /// operations of the currently active alternative.
    //***************************************************************************
    template <bool IsAllTriviallyCopyable, typename... TTypes>
    struct variant_trivially_destructible_base
    {
      // Reserve an additional index value for the valueless state.
      using type_id_t                            = etl::smallest_uint_for_value_t<sizeof...(TTypes)>;
      static constexpr type_id_t Invalid_Type_Id = etl::integral_limits<type_id_t>::max;

      variadic_union<TTypes...> data;
      type_id_t                 type_id;

      constexpr variant_trivially_destructible_base() noexcept
        : data()
        , type_id(Invalid_Type_Id)
      {
      }

      constexpr variant_trivially_destructible_base(size_t id) noexcept
        : data()
        , type_id(static_cast<type_id_t>(id))
      {
      }

      template <size_t Index, typename T>
      constexpr variant_trivially_destructible_base(etl::in_place_index_t<Index>, T&& value,
                                                    size_t id) noexcept(etl::is_nothrow_constructible<etl::nth_type_t<Index, TTypes...>, T>::value)
        : data(etl::in_place_index_t<Index>{}, etl::forward<T>(value))
        , type_id(static_cast<type_id_t>(id))
      {
      }

      variant_trivially_destructible_base(const variant_trivially_destructible_base& other) noexcept(
        etl::conjunction<etl::is_nothrow_copy_constructible<TTypes>...>::value)
        : data()
        , type_id(other.type_id)
      {
        copy_construct_from(other);
      }

      variant_trivially_destructible_base(variant_trivially_destructible_base&& other) noexcept(
        etl::conjunction<etl::is_nothrow_move_constructible<TTypes>...>::value)
        : data()
        , type_id(other.type_id)
      {
        move_construct_from(other);
      }

      variant_trivially_destructible_base&
        operator=(const variant_trivially_destructible_base& other) noexcept(etl::conjunction<etl::is_nothrow_copy_constructible<TTypes>...>::value
                                                                             && etl::conjunction<etl::is_nothrow_copy_assignable<TTypes>...>::value)
      {
        if (this != &other)
        {
          copy_assign_from(other);
        }
        return *this;
      }

      variant_trivially_destructible_base&
        operator=(variant_trivially_destructible_base&& other) noexcept(etl::conjunction<etl::is_nothrow_move_constructible<TTypes>...>::value
                                                                        && etl::conjunction<etl::is_nothrow_move_assignable<TTypes>...>::value)
      {
        if (this != &other)
        {
          move_assign_from(other);
        }
        return *this;
      }

      ~variant_trivially_destructible_base() = default;

    private:

      //*******************************************
      // Dispatch to the active alternative's own copy/move operations.
      // The active union member shares its address with the union, so the
      // raw-pointer dispatch places the new object in the correct storage.
      //*******************************************
      void copy_construct_from(const variant_trivially_destructible_base& other)
      {
        if (other.type_id != Invalid_Type_Id)
        {
          variant_operations<0, TTypes...>::copy(reinterpret_cast<char*>(&data), reinterpret_cast<const char*>(&other.data), other.type_id);
        }
      }

      void move_construct_from(variant_trivially_destructible_base& other)
      {
        if (other.type_id != Invalid_Type_Id)
        {
          variant_operations<0, TTypes...>::move(reinterpret_cast<char*>(&data), reinterpret_cast<const char*>(&other.data), other.type_id);
        }
      }

      void copy_assign_from(const variant_trivially_destructible_base& other)
      {
        if ((type_id != Invalid_Type_Id) && (type_id != other.type_id))
        {
          variant_operations<0, TTypes...>::destroy(reinterpret_cast<char*>(&data), type_id);
          type_id = Invalid_Type_Id;
        }

        if (other.type_id != Invalid_Type_Id)
        {
          variant_operations<0, TTypes...>::copy_assign_or_construct(reinterpret_cast<char*>(&data), reinterpret_cast<const char*>(&other.data),
                                                                     other.type_id, type_id == Invalid_Type_Id);
          type_id = other.type_id;
        }
      }

      void move_assign_from(variant_trivially_destructible_base& other)
      {
        if ((type_id != Invalid_Type_Id) && (type_id != other.type_id))
        {
          variant_operations<0, TTypes...>::destroy(reinterpret_cast<char*>(&data), type_id);
          type_id = Invalid_Type_Id;
        }

        if (other.type_id != Invalid_Type_Id)
        {
          variant_operations<0, TTypes...>::move_assign_or_construct(reinterpret_cast<char*>(&data), reinterpret_cast<const char*>(&other.data),
                                                                     other.type_id, type_id == Invalid_Type_Id);
          type_id = other.type_id;
        }
      }
    };

    //***************************************************************************
    /// Specialisation for when all of the types are trivially copyable.
    /// All of the copy and move operations are defaulted, so that they are
    /// trivial and the variant itself is trivially copyable. See P0602R4.
    //***************************************************************************
    template <typename... TTypes>
    struct variant_trivially_destructible_base<true, TTypes...>
    {
      // Reserve an additional index value for the valueless state.
      using type_id_t                            = etl::smallest_uint_for_value_t<sizeof...(TTypes)>;
      static constexpr type_id_t Invalid_Type_Id = etl::integral_limits<type_id_t>::max;

      variadic_union<TTypes...> data;
      type_id_t                 type_id;

      constexpr variant_trivially_destructible_base() noexcept
        : data()
        , type_id(Invalid_Type_Id)
      {
      }

      constexpr variant_trivially_destructible_base(size_t id) noexcept
        : data()
        , type_id(static_cast<type_id_t>(id))
      {
      }

      template <size_t Index, typename T>
      constexpr variant_trivially_destructible_base(etl::in_place_index_t<Index>, T&& value,
                                                    size_t id) noexcept(etl::is_nothrow_constructible<etl::nth_type_t<Index, TTypes...>, T>::value)
        : data(etl::in_place_index_t<Index>{}, etl::forward<T>(value))
        , type_id(static_cast<type_id_t>(id))
      {
      }

      variant_trivially_destructible_base(const variant_trivially_destructible_base&)            = default;
      variant_trivially_destructible_base(variant_trivially_destructible_base&&)                 = default;
      variant_trivially_destructible_base& operator=(const variant_trivially_destructible_base&) = default;
      variant_trivially_destructible_base& operator=(variant_trivially_destructible_base&&)      = default;
      ~variant_trivially_destructible_base()                                                     = default;
    };

    //***************************************************************************
    /// variant_base specialisation for trivially destructible types.
    /// Uses variadic_union storage. Destructor is trivial (defaulted), making
    /// the variant a literal type eligible for constexpr / ROM placement.
    /// No operation function pointer is needed since destroy/copy/move are
    /// all handled without indirection for trivially destructible types.
    /// The copy and move operations are inherited so that they are trivial
    /// when every alternative is trivially copyable.
    //***************************************************************************
    template <typename... TTypes>
    struct variant_base<true, TTypes...> : public variant_trivially_destructible_base<are_all_trivially_copyable<TTypes...>::value, TTypes...>
    {
      typedef variant_trivially_destructible_base<are_all_trivially_copyable<TTypes...>::value, TTypes...> base_t;

      constexpr variant_base() noexcept
        : base_t()
      {
      }

      constexpr variant_base(size_t id) noexcept
        : base_t(id)
      {
      }

      template <size_t Index, typename T>
      constexpr variant_base(etl::in_place_index_t<Index>, T&& value,
                             size_t id) noexcept(etl::is_nothrow_constructible<etl::nth_type_t<Index, TTypes...>, T>::value)
        : base_t(etl::in_place_index_t<Index>{}, etl::forward<T>(value), id)
      {
      }
    };

    //*******************************************
    /// Trait: are all types copy constructible?
    //*******************************************
    template <typename... TTypes>
    struct are_all_copy_constructible : etl::conjunction<etl::is_copy_constructible<TTypes>...>
    {
    };

    //*******************************************
    /// Trait: are all types move constructible?
    //*******************************************
    template <typename... TTypes>
    struct are_all_move_constructible : etl::conjunction<etl::is_move_constructible<TTypes>...>
    {
    };

    //*******************************************
    /// Trait: are all types copy assignable?
    //*******************************************
    template <typename... TTypes>
    struct are_all_copy_assignable : etl::conjunction<etl::is_copy_assignable<TTypes>...>
    {
    };

    //*******************************************
    /// Trait: are all types move assignable?
    //*******************************************
    template <typename... TTypes>
    struct are_all_move_assignable : etl::conjunction<etl::is_move_assignable<TTypes>...>
    {
    };

    //*******************************************
    /// Flat base that conditionally deletes the copy and move CONSTRUCTORS.
    /// Every special member is declared directly (no intermediate bases) so
    /// that MSVC does not spuriously delete the defaulted move members when a
    /// sibling/base subobject has a deleted special member.
    //*******************************************
    template <bool IsCopyConstructible, bool IsMoveConstructible>
    struct variant_constructor_control
    {
      variant_constructor_control()                                              = default;
      variant_constructor_control(const variant_constructor_control&)            = default;
      variant_constructor_control(variant_constructor_control&&)                 = default;
      variant_constructor_control& operator=(const variant_constructor_control&) = default;
      variant_constructor_control& operator=(variant_constructor_control&&)      = default;
    };

    template <>
    struct variant_constructor_control<false, true>
    {
      variant_constructor_control()                                              = default;
      variant_constructor_control(const variant_constructor_control&)            = delete;
      variant_constructor_control(variant_constructor_control&&)                 = default;
      variant_constructor_control& operator=(const variant_constructor_control&) = default;
      variant_constructor_control& operator=(variant_constructor_control&&)      = default;
    };

    template <>
    struct variant_constructor_control<true, false>
    {
      variant_constructor_control()                                              = default;
      variant_constructor_control(const variant_constructor_control&)            = default;
      variant_constructor_control(variant_constructor_control&&)                 = delete;
      variant_constructor_control& operator=(const variant_constructor_control&) = default;
      variant_constructor_control& operator=(variant_constructor_control&&)      = default;
    };

    template <>
    struct variant_constructor_control<false, false>
    {
      variant_constructor_control()                                              = default;
      variant_constructor_control(const variant_constructor_control&)            = delete;
      variant_constructor_control(variant_constructor_control&&)                 = delete;
      variant_constructor_control& operator=(const variant_constructor_control&) = default;
      variant_constructor_control& operator=(variant_constructor_control&&)      = default;
    };

    //*******************************************
    /// Flat base that conditionally deletes the copy and move ASSIGNMENT
    /// operators. Every special member is declared directly (see the note on
    /// variant_constructor_control above).
    //*******************************************
    template <bool IsCopyAssignable, bool IsMoveAssignable>
    struct variant_assignment_control
    {
      variant_assignment_control()                                             = default;
      variant_assignment_control(const variant_assignment_control&)            = default;
      variant_assignment_control(variant_assignment_control&&)                 = default;
      variant_assignment_control& operator=(const variant_assignment_control&) = default;
      variant_assignment_control& operator=(variant_assignment_control&&)      = default;
    };

    template <>
    struct variant_assignment_control<false, true>
    {
      variant_assignment_control()                                             = default;
      variant_assignment_control(const variant_assignment_control&)            = default;
      variant_assignment_control(variant_assignment_control&&)                 = default;
      variant_assignment_control& operator=(const variant_assignment_control&) = delete;
      variant_assignment_control& operator=(variant_assignment_control&&)      = default;
    };

    template <>
    struct variant_assignment_control<true, false>
    {
      variant_assignment_control()                                             = default;
      variant_assignment_control(const variant_assignment_control&)            = default;
      variant_assignment_control(variant_assignment_control&&)                 = default;
      variant_assignment_control& operator=(const variant_assignment_control&) = default;
      variant_assignment_control& operator=(variant_assignment_control&&)      = delete;
    };

    template <>
    struct variant_assignment_control<false, false>
    {
      variant_assignment_control()                                             = default;
      variant_assignment_control(const variant_assignment_control&)            = default;
      variant_assignment_control(variant_assignment_control&&)                 = default;
      variant_assignment_control& operator=(const variant_assignment_control&) = delete;
      variant_assignment_control& operator=(variant_assignment_control&&)      = delete;
    };
  } // namespace private_variant

  //***************************************************************************
  /// A template class that can store any of the types defined in the template parameter list.
  ///\ingroup variant
  //***************************************************************************
  template <typename... TTypes>
  class variant
    : private private_variant::variant_base<private_variant::are_all_trivially_destructible<TTypes...>::value, TTypes...>
    , private private_variant::variant_constructor_control< private_variant::are_all_copy_constructible<TTypes...>::value,
                                                            private_variant::are_all_move_constructible<TTypes...>::value>
    , private private_variant::variant_assignment_control<
        private_variant::are_all_copy_constructible<TTypes...>::value && private_variant::are_all_copy_assignable<TTypes...>::value,
        private_variant::are_all_move_constructible<TTypes...>::value && private_variant::are_all_move_assignable<TTypes...>::value>
  {
    using base_type = private_variant::variant_base<private_variant::are_all_trivially_destructible<TTypes...>::value, TTypes...>;

    static constexpr bool Is_Trivially_Destructible_Suite = private_variant::are_all_trivially_destructible<TTypes...>::value;

  public:

    using type_list = etl::type_list<TTypes...>;

    //***************************************************************************
    /// get() is a friend function.
    //***************************************************************************
    template <size_t Index, typename... VTypes>
    friend ETL_CONSTEXPR14 etl::variant_alternative_t<Index, etl::variant<VTypes...> >& get(etl::variant<VTypes...>& v);

    template <size_t Index, typename... VTypes>
    friend ETL_CONSTEXPR14 etl::variant_alternative_t<Index, etl::variant<VTypes...> >&& get(etl::variant<VTypes...>&& v);

    template <size_t Index, typename... VTypes>
    friend ETL_CONSTEXPR14 const etl::variant_alternative_t<Index, const etl::variant<VTypes...> >& get(const etl::variant<VTypes...>& v);

    template <size_t Index, typename... VTypes>
    friend ETL_CONSTEXPR14 const etl::variant_alternative_t<Index, const etl::variant<VTypes...> >&& get(const etl::variant<VTypes...>&& v);

    template <typename T, typename... VTypes>
    friend ETL_CONSTEXPR14 T& get(etl::variant<VTypes...>& v);

    template <typename T, typename... VTypes>
    friend ETL_CONSTEXPR14 T&& get(etl::variant<VTypes...>&& v);

    template <typename T, typename... VTypes>
    friend ETL_CONSTEXPR14 const T& get(const etl::variant<VTypes...>& v);

    template <typename T, typename... VTypes>
    friend ETL_CONSTEXPR14 const T&& get(const etl::variant<VTypes...>&& v);

    template < class T, typename... VTypes >
    friend ETL_CONSTEXPR14 etl::add_pointer_t<T> get_if(etl::variant<VTypes...>* pv) ETL_NOEXCEPT;

    template < class T, typename... VTypes >
    friend ETL_CONSTEXPR14 etl::add_pointer_t<const T> get_if(const etl::variant<VTypes...>* pv) ETL_NOEXCEPT;

  private:

    //*******************************************
    // Get the index of a type.
    //*******************************************
    template <typename T>
    using index_of_type = etl::type_list_index_of_type<etl::type_list<TTypes...>, etl::remove_cvref_t<T> >;

    //*******************************************
    // Get the type from the index.
    //*******************************************
    template <size_t Index>
    using type_from_index = typename etl::type_list_type_at_index<etl::type_list<TTypes...>, Index>::type;

    //*******************************************
    // Bring base members into scope.
    //*******************************************
    using base_type::data;
    using base_type::Invalid_Type_Id;
    using base_type::type_id;

  public:

    //***************************************************************************
    /// Default constructor.
    /// Constructs a variant holding the value-initialized value of the first alternative (index() is zero).
    //***************************************************************************
  #include "diagnostic_uninitialized_push.h"
    template <bool Trivial = Is_Trivially_Destructible_Suite, etl::enable_if_t<!Trivial, int> = 0>
    ETL_CONSTEXPR14 variant() noexcept(etl::is_nothrow_default_constructible<type_from_index<0U> >::value)
    {
      using type = type_from_index<0U>;

      default_construct_in_place<type>(data);
      type_id = 0U;
    }

    template <bool Trivial = Is_Trivially_Destructible_Suite, etl::enable_if_t<Trivial, int> = 0>
    constexpr variant() noexcept(etl::is_nothrow_default_constructible<type_from_index<0U> >::value)
      : base_type(etl::in_place_index_t<0>{}, type_from_index<0U>{}, 0U)
    {
    }
  #include "diagnostic_pop.h"

    //***************************************************************************
    /// Construct from a value.
    //***************************************************************************
  #include "diagnostic_uninitialized_push.h"
    template < typename T, bool Trivial_ = Is_Trivially_Destructible_Suite,
               etl::enable_if_t< !etl::is_same<etl::remove_cvref_t<T>, variant>::value && !Trivial_
                                   && !private_variant::is_in_place_tag<etl::remove_cvref_t<T> >::value,
                                 int>  = 0,
               size_t AlternativeIndex = private_variant::select_alternative_index<T, TTypes...>::value,
               typename TAlternative = type_from_index<AlternativeIndex>, etl::enable_if_t<etl::is_constructible<TAlternative, T>::value, int> = 0>
    ETL_CONSTEXPR14 variant(T&& value)
      : base_type(AlternativeIndex)
    {
      construct_in_place<TAlternative>(data, etl::forward<T>(value));
    }

    template < typename T, bool Trivial_ = Is_Trivially_Destructible_Suite,
               etl::enable_if_t<!etl::is_same<etl::remove_cvref_t<T>, variant>::value && Trivial_
                                  && !private_variant::is_in_place_tag<etl::remove_cvref_t<T> >::value,
                                int>   = 0,
               size_t AlternativeIndex = private_variant::select_alternative_index<T, TTypes...>::value,
               typename TAlternative = type_from_index<AlternativeIndex>, etl::enable_if_t<etl::is_constructible<TAlternative, T>::value, int> = 0 >
    constexpr variant(T&& value)
      : base_type(etl::in_place_index_t<AlternativeIndex>{}, etl::forward<T>(value), AlternativeIndex)
    {
    }
  #include "diagnostic_pop.h"

    //***************************************************************************
    /// Construct with no alternative.
    /// The caller is expected to emplace one; until it does the variant is valueless.
    /// Lets a caller choose the alternative at run time without a temporary variant.
    //***************************************************************************
    ETL_CONSTEXPR14 explicit variant(private_variant::valueless_t) ETL_NOEXCEPT
      : base_type()
    {
    }

    //***************************************************************************
    /// Construct from arguments.
    //***************************************************************************
  #include "diagnostic_uninitialized_push.h"
    template <typename T, typename... TArgs, bool Trivial_ = Is_Trivially_Destructible_Suite,
              etl::enable_if_t<!Trivial_ && etl::is_one_of<etl::remove_cvref_t<T>, TTypes...>::value, int> = 0>
    ETL_CONSTEXPR14 explicit variant(etl::in_place_type_t<T>, TArgs&&... args)
      : base_type(index_of_type<T>::value)
    {
      construct_in_place_args<etl::remove_cvref_t<T> >(data, etl::forward<TArgs>(args)...);
    }

    template <typename T, typename... TArgs, bool Trivial_ = Is_Trivially_Destructible_Suite,
              etl::enable_if_t<Trivial_ && etl::is_one_of<etl::remove_cvref_t<T>, TTypes...>::value, int> = 0>
    constexpr explicit variant(etl::in_place_type_t<T>, TArgs&&... args)
      : base_type(etl::in_place_index_t<index_of_type<T>::value>{}, etl::remove_cvref_t<T>(etl::forward<TArgs>(args)...), index_of_type<T>::value)
    {
    }
  #include "diagnostic_pop.h"

    //***************************************************************************
    /// Construct from arguments.
    //***************************************************************************
  #include "diagnostic_uninitialized_push.h"
    template <size_t Index, typename... TArgs, bool Trivial_ = Is_Trivially_Destructible_Suite,
              etl::enable_if_t<!Trivial_ && (Index < sizeof...(TTypes)), int> = 0>
    ETL_CONSTEXPR14 explicit variant(etl::in_place_index_t<Index>, TArgs&&... args)
      : base_type(Index)
    {
      using type = type_from_index<Index>;
      construct_in_place_args<type>(data, etl::forward<TArgs>(args)...);
    }

    template <size_t Index, typename... TArgs, bool Trivial_ = Is_Trivially_Destructible_Suite,
              etl::enable_if_t<Trivial_ && (Index < sizeof...(TTypes)), int> = 0>
    constexpr explicit variant(etl::in_place_index_t<Index>, TArgs&&... args)
      : base_type(etl::in_place_index_t<Index>{}, type_from_index<Index>(etl::forward<TArgs>(args)...), Index)
    {
    }
  #include "diagnostic_pop.h"

  #if ETL_HAS_INITIALIZER_LIST
      //***************************************************************************
      /// Construct from type, initializer_list and arguments.
      //***************************************************************************
    #include "diagnostic_uninitialized_push.h"
    template <typename T, typename U, typename... TArgs, etl::enable_if_t<etl::is_one_of<etl::remove_cvref_t<T>, TTypes...>::value, int> = 0>
    ETL_CONSTEXPR14 explicit variant(etl::in_place_type_t<T>, std::initializer_list<U> init, TArgs&&... args)
      : base_type(index_of_type<T>::value)
    {
      construct_in_place_args<etl::remove_cvref_t<T> >(data, init, etl::forward<TArgs>(args)...);
    }
    #include "diagnostic_pop.h"

      //***************************************************************************
      /// Construct from index, initializer_list and arguments.
      //***************************************************************************
    #include "diagnostic_uninitialized_push.h"
    template <size_t Index, typename U, typename... TArgs, etl::enable_if_t<(Index < sizeof...(TTypes)), int> = 0>
    ETL_CONSTEXPR14 explicit variant(etl::in_place_index_t<Index>, std::initializer_list<U> init, TArgs&&... args)
      : base_type(Index)
    {
      using type = type_from_index<Index>;
      construct_in_place_args<type>(data, init, etl::forward<TArgs>(args)...);
    }
    #include "diagnostic_pop.h"
  #endif

    //***************************************************************************
    /// Copy constructor.
    ///\param other The other variant object to copy.
    //***************************************************************************
    variant(const variant& other) = default;

    //***************************************************************************
    /// Move constructor.
    ///\param other The other variant object to copy.
    //***************************************************************************
    variant(variant&& other) = default;

    //***************************************************************************
    /// Destructor.
    /// Handled by variant_base (trivial for trivially destructible types,
    /// non-trivial otherwise).
    //***************************************************************************
    // ~variant() is provided by base_type

    //***************************************************************************
    /// Emplace by type with variadic constructor parameters.
    //***************************************************************************
    template <typename T, typename... TArgs, etl::enable_if_t<etl::is_one_of<T, TTypes...>::value, int> = 0>
    T& emplace(TArgs&&... args) ETL_NOEXCEPT_IF((etl::is_nothrow_constructible<etl::remove_cvref_t<T>, TArgs...>::value))
    {
      using type = etl::remove_cvref_t<T>;

      do_destroy();
      do_emplace<type>(etl::forward<TArgs>(args)...);

      type_id = index_of_type<T>::value;

      return get_value<index_of_type<T>::value>();
    }

  #if ETL_HAS_INITIALIZER_LIST
    //***************************************************************************
    /// Emplace by type with variadic constructor parameters.
    //***************************************************************************
    template <typename T, typename U, typename... TArgs, etl::enable_if_t<etl::is_one_of<T, TTypes...>::value, int> = 0>
    T& emplace(std::initializer_list<U> il, TArgs&&... args)
      ETL_NOEXCEPT_IF((etl::is_nothrow_constructible<etl::remove_cvref_t<T>, std::initializer_list<U>, TArgs...>::value))
    {
      using type = etl::remove_cvref_t<T>;

      do_destroy();
      do_emplace<type>(il, etl::forward<TArgs>(args)...);

      type_id = index_of_type<T>::value;

      return get_value<index_of_type<T>::value>();
    }
  #endif

    //***************************************************************************
    /// Emplace by index with variadic constructor parameters.
    //***************************************************************************
    template <size_t Index, typename... TArgs, etl::enable_if_t<(Index < sizeof...(TTypes)), int> = 0>
    typename etl::variant_alternative_t<Index, variant<TTypes...> >& emplace(TArgs&&... args)
      ETL_NOEXCEPT_IF((etl::is_nothrow_constructible<type_from_index<Index>, TArgs...>::value))
    {
      using type = type_from_index<Index>;

      do_destroy();
      do_emplace<type>(etl::forward<TArgs>(args)...);

      type_id = Index;

      return get_value<Index>();
    }

  #if ETL_HAS_INITIALIZER_LIST
    //***************************************************************************
    /// Emplace by index with variadic constructor parameters.
    //***************************************************************************
    template <size_t Index, typename U, typename... TArgs, etl::enable_if_t<(Index < sizeof...(TTypes)), int> = 0>
    typename etl::variant_alternative_t<Index, variant<TTypes...> >& emplace(std::initializer_list<U> il, TArgs&&... args)
      ETL_NOEXCEPT_IF((etl::is_nothrow_constructible<type_from_index<Index>, std::initializer_list<U>, TArgs...>::value))
    {
      using type = type_from_index<Index>;

      do_destroy();
      do_emplace<type>(il, etl::forward<TArgs>(args)...);

      type_id = Index;

      return get_value<Index>();
    }
  #endif

    //***************************************************************************
    /// Move assignment operator for type.
    ///\param value The value to assign.
    //***************************************************************************
    template < typename T, etl::enable_if_t<!etl::is_same<etl::remove_cvref_t<T>, variant>::value, int> = 0,
               size_t AlternativeIndex = private_variant::select_alternative_index<T, TTypes...>::value,
               typename TAlternative = type_from_index<AlternativeIndex>, etl::enable_if_t<etl::is_constructible<TAlternative, T>::value, int> = 0>
    variant& operator=(T&& value)
    {
      do_destroy();
      do_construct<TAlternative>(etl::forward<T>(value));

      type_id = AlternativeIndex;

      return *this;
    }

    //***************************************************************************
    /// Assignment operator for variant type.
    ///\param other The variant to assign.
    //***************************************************************************
    variant& operator=(const variant& other) = default;

    //***************************************************************************
    /// Move assignment operator for variant type.
    ///\param other The variant to assign.
    //***************************************************************************
    variant& operator=(variant&& other) = default;

    //***************************************************************************
    /// Checks whether the variant doesn't contain a valid value.
    ///\return <b>true</b> if the value is invalid, otherwise <b>false</b>.
    //***************************************************************************
    constexpr bool valueless_by_exception() const ETL_NOEXCEPT
    {
      return type_id == Invalid_Type_Id;
    }

    //***************************************************************************
    /// Gets the index of the type currently stored or variant_npos
    //***************************************************************************
    constexpr size_t index() const ETL_NOEXCEPT
    {
      return valueless_by_exception() ? variant_npos : size_t(type_id);
    }

    //***************************************************************************
    /// Checks to see if the type T is one of the variant's supported types.
    /// For compatibility with legacy variant API.
    ///\return <b>true</b> if it is, otherwise <b>false</b>.
    //***************************************************************************
    template <typename T>
    static constexpr bool is_supported_type()
    {
      return etl::is_one_of<etl::remove_cvref_t<T>, TTypes...>::value;
    }

    //***************************************************************************
    /// Checks to see if the type currently stored is the same as that specified in the template parameter.
    /// For compatibility with legacy variant API.
    ///\return <b>true</b> if it is the specified type, otherwise <b>false</b>.
    //***************************************************************************
    template <typename T, etl::enable_if_t<is_supported_type<T>(), int> = 0>
    constexpr bool is_type() const ETL_NOEXCEPT
    {
      return (type_id == index_of_type<T>::value);
    }

    //***************************************************************************
    template <typename T, etl::enable_if_t<!is_supported_type<T>(), int> = 0>
    constexpr bool is_type() const ETL_NOEXCEPT
    {
      return false;
    }

    //***************************************************************************
    /// Checks if the other variant holds the same type as the current stored type.
    /// For variants with the same type declarations.
    /// For compatibility with legacy variant API.
    ///\return <b>true</b> if the types are the same, otherwise <b>false</b>.
    //***************************************************************************
    constexpr bool is_same_type(const variant& other) const
    {
      return type_id == other.type_id;
    }

    //***************************************************************************
    /// Swaps this variant with another.
    //***************************************************************************
    void swap(variant& rhs) ETL_NOEXCEPT
    {
      variant temp(etl::move(*this));
      *this = etl::move(rhs);
      rhs   = etl::move(temp);
    }

    //***************************************************************************
    /// Accept an etl::visitor.
    //***************************************************************************
    template <typename TVisitor>
    etl::enable_if_t<etl::is_visitor<TVisitor>::value, void> accept(TVisitor& v)
    {
  #if ETL_USING_CPP17 && !defined(ETL_VARIANT_FORCE_CPP11)
      do_visitor(v, etl::make_index_sequence<sizeof...(TTypes)>{});
  #else
      do_visitor<sizeof...(TTypes)>(v);
  #endif
    }

    //***************************************************************************
    /// Accept an etl::visitor.
    //***************************************************************************
    template <typename TVisitor>
    etl::enable_if_t<etl::is_visitor<TVisitor>::value, void> accept(TVisitor& v) const
    {
  #if ETL_USING_CPP17 && !defined(ETL_VARIANT_FORCE_CPP11)
      do_visitor(v, etl::make_index_sequence<sizeof...(TTypes)>{});
  #else
      do_visitor<sizeof...(TTypes)>(v);
  #endif
    }

    //***************************************************************************
    /// Accept a generic functor.
    //***************************************************************************
    template <typename TVisitor>
    etl::enable_if_t<!etl::is_visitor<TVisitor>::value, void> accept(TVisitor& v)
    {
  #if ETL_USING_CPP17 && !defined(ETL_VARIANT_FORCE_CPP11)
      do_operator(v, etl::make_index_sequence<sizeof...(TTypes)>{});
  #else
      do_operator<sizeof...(TTypes)>(v);
  #endif
    }

    //***************************************************************************
    /// Accept a generic functor.
    //***************************************************************************
    template <typename TVisitor>
    etl::enable_if_t<!etl::is_visitor<TVisitor>::value, void> accept(TVisitor& v) const
    {
  #if ETL_USING_CPP17 && !defined(ETL_VARIANT_FORCE_CPP11)
      do_operator(v, etl::make_index_sequence<sizeof...(TTypes)>{});
  #else
      do_operator<sizeof...(TTypes)>(v);
  #endif
    }

    //***************************************************************************
    /// Accept an etl::visitor.
    /// Deprecated.
    //***************************************************************************
    template <typename TVisitor>
  #if !defined(ETL_IN_UNIT_TEST)
    ETL_DEPRECATED_REASON("Replace with accept()")
  #endif
    void
      accept_visitor(TVisitor& v)
    {
  #if ETL_USING_CPP17 && !defined(ETL_VARIANT_FORCE_CPP11)
      do_visitor(v, etl::make_index_sequence<sizeof...(TTypes)>{});
  #else
      do_visitor<sizeof...(TTypes)>(v);
  #endif
    }

    //***************************************************************************
    /// Accept an etl::visitor.
    /// Deprecated.
    //***************************************************************************
    template <typename TVisitor>
  #if !defined(ETL_IN_UNIT_TEST)
    ETL_DEPRECATED_REASON("Replace with accept()")
  #endif
    void
      accept_visitor(TVisitor& v) const
    {
  #if ETL_USING_CPP17 && !defined(ETL_VARIANT_FORCE_CPP11)
      do_visitor(v, etl::make_index_sequence<sizeof...(TTypes)>{});
  #else
      do_visitor<sizeof...(TTypes)>(v);
  #endif
    }

    //***************************************************************************
    /// Accept a generic functor.
    /// Deprecated.
    //***************************************************************************
    template <typename TVisitor>
  #if !defined(ETL_IN_UNIT_TEST)
    ETL_DEPRECATED_REASON("Replace with accept()")
  #endif
    void
      accept_functor(TVisitor& v)
    {
  #if ETL_USING_CPP17 && !defined(ETL_VARIANT_FORCE_CPP11)
      do_operator(v, etl::make_index_sequence<sizeof...(TTypes)>{});
  #else
      do_operator<sizeof...(TTypes)>(v);
  #endif
    }

    //***************************************************************************
    /// Accept a generic functor.
    /// Deprecated.
    //***************************************************************************
    template <typename TVisitor>
  #if !defined(ETL_IN_UNIT_TEST)
    ETL_DEPRECATED_REASON("Replace with accept()")
  #endif
    void
      accept_functor(TVisitor& v) const
    {
  #if ETL_USING_CPP17 && !defined(ETL_VARIANT_FORCE_CPP11)
      do_operator(v, etl::make_index_sequence<sizeof...(TTypes)>{});
  #else
      do_operator<sizeof...(TTypes)>(v);
  #endif
    }

  private:

    //***************************************************************************
    /// Construct the type in-place via perfect forwarding.
    //***************************************************************************
    template <typename T, typename U>
    static void construct_in_place(char* pstorage, U&& value)
    {
      using type = etl::remove_cvref_t<T>;

      ::new (pstorage) type(etl::forward<U>(value));
    }

    //***************************************************************************
    /// Construct the type in-place. Variadic args.
    //***************************************************************************
    template <typename T, typename... TArgs>
    static void construct_in_place_args(char* pstorage, TArgs&&... args)
    {
      using type = etl::remove_cvref_t<T>;

      ::new (pstorage) type(etl::forward<TArgs>(args)...);
    }

    //***************************************************************************
    /// Default construct the type in-place.
    //***************************************************************************
    template <typename T>
    static void default_construct_in_place(char* pstorage) ETL_NOEXCEPT_IF((etl::is_nothrow_default_constructible<etl::remove_cvref_t<T> >::value))
    {
      using type = etl::remove_cvref_t<T>;

      ::new (pstorage) type();
    }

    //***************************************************************************
    /// Destroy the currently held value (only for non-trivially destructible).
    //***************************************************************************
    void do_destroy()
    {
      do_destroy_impl(etl::integral_constant<bool, Is_Trivially_Destructible_Suite>{});

      type_id = Invalid_Type_Id;
    }

    void do_destroy_impl(etl::integral_constant<bool, true>)
    {
      // Trivially destructible: no-op.
    }

    void do_destroy_impl(etl::integral_constant<bool, false>)
    {
      private_variant::variant_operations<0, TTypes...>::destroy(data, type_id);
    }

    //***************************************************************************
    /// Emplace-construct the alternative in place from forwarded args.
    /// No temporary, so no move/copy is required (works for move-hostile types).
    //***************************************************************************
    template <typename T, typename... TArgs>
    void do_emplace(TArgs&&... args)
    {
      do_emplace_impl<T>(etl::integral_constant<bool, Is_Trivially_Destructible_Suite>{}, etl::forward<TArgs>(args)...);
    }

    // Trivially destructible suite: storage is a variadic_union. The old member is
    // trivially destructible, so placement-new of the new member is well-defined at
    // runtime (emplace is not constexpr, so placement-new is permitted here).
    template <typename T, typename... TArgs>
    void do_emplace_impl(etl::integral_constant<bool, true>, TArgs&&... args)
    {
      ::new (static_cast<void*>(etl::addressof(private_variant::variadic_union_get<index_of_type<T>::value>(data)))) T(etl::forward<TArgs>(args)...);
    }

    // Non-trivially destructible suite: storage is an uninitialized_buffer.
    template <typename T, typename... TArgs>
    void do_emplace_impl(etl::integral_constant<bool, false>, TArgs&&... args)
    {
      ::new (static_cast<char*>(data)) T(etl::forward<TArgs>(args)...);
    }

    //***************************************************************************
    /// Construct a value in the union or buffer storage.
    //***************************************************************************
    template <typename T, typename U>
    void do_construct(U&& value)
    {
      do_construct_impl<T>(etl::forward<U>(value), etl::integral_constant<bool, Is_Trivially_Destructible_Suite>{});
    }

    template <typename T, typename U>
    void do_construct_impl(U&& value, etl::integral_constant<bool, true>)
    {
      // Begin the lifetime of the new alternative via placement new. The target
      // union member is not alive after do_destroy(), and the alternative may be
      // non-assignable (e.g. reference or const members), so assignment would be
      // both undefined behaviour and ill-formed for such types. Use etl::addressof
      // so the raw storage address is used even for types that overload operator&.
      ::new (static_cast<void*>(etl::addressof(private_variant::variadic_union_get<index_of_type<T>::value>(data)))) T(etl::forward<U>(value));
    }

    template <typename T, typename U>
    void do_construct_impl(U&& value, etl::integral_constant<bool, false>)
    {
      // Non-trivially destructible: use placement new.
      ::new (static_cast<char*>(data)) T(etl::forward<U>(value));
    }

  #if ETL_USING_CPP17 && !defined(ETL_VARIANT_FORCE_CPP11)
    //***************************************************************************
    /// Call the relevant visitor by attempting each one.
    //***************************************************************************
    template <typename TVisitor, size_t... I>
    void do_visitor(TVisitor& visitor, etl::index_sequence<I...>)
    {
      (attempt_visitor<I>(visitor) || ...);
    }

    //***************************************************************************
    /// Call the relevant visitor by attempting each one.
    //***************************************************************************
    template <typename TVisitor, size_t... I>
    void do_visitor(TVisitor& visitor, etl::index_sequence<I...>) const
    {
      (attempt_visitor<I>(visitor) || ...);
    }

    //***************************************************************************
    /// Attempt to call a visitor.
    //***************************************************************************
    template <size_t Index, typename TVisitor>
    bool attempt_visitor(TVisitor& visitor)
    {
      if (Index == index())
      {
        // Workaround for MSVC (2023/05/13)
        // It doesn't compile 'visitor.visit(etl::get<Index>(*this))' correctly for C++17 & C++20.
        // Changed all of the instances for consistency.
        auto& v = etl::get<Index>(*this);
        visitor.visit(v);
        return true;
      }
      else
      {
        return false;
      }
    }

    //***************************************************************************
    /// Attempt to call a visitor.
    //***************************************************************************
    template <size_t Index, typename TVisitor>
    bool attempt_visitor(TVisitor& visitor) const
    {
      if (Index == index())
      {
        // Workaround for MSVC (2023/05/13)
        // It doesn't compile 'visitor.visit(etl::get<Index>(*this))' correctly for C++17 & C++20.
        // Changed all of the instances for consistency.
        auto& v = etl::get<Index>(*this);
        visitor.visit(v);
        return true;
      }
      else
      {
        return false;
      }
    }

  #else

    //***************************************************************************
    /// Call the relevant visitor.
    //***************************************************************************
    template <size_t NTypes, typename TVisitor>
    void do_visitor(TVisitor& visitor)
    {
      do_visitor_at(visitor, etl::make_index_sequence<NTypes>{});
    }

    //***************************************************************************
    /// Call the relevant visitor.
    //***************************************************************************
    template <size_t NTypes, typename TVisitor>
    void do_visitor(TVisitor& visitor) const
    {
      do_visitor_at(visitor, etl::make_index_sequence<NTypes>{});
    }

    //***************************************************************************
    /// Base case: exactly one index remains.
    /// Check Index against this->index() to see if it's actually the match.
    //***************************************************************************
    template <typename TVisitor, size_t Index>
    void do_visitor_at(TVisitor& visitor, etl::index_sequence<Index>)
    {
      if (Index == index())
      {
        visitor.visit(etl::get<Index>(*this));
      }
    }

    template <typename TVisitor, size_t Index>
    void do_visitor_at(TVisitor& visitor, etl::index_sequence<Index>) const
    {
      if (Index == index())
      {
        visitor.visit(etl::get<Index>(*this));
      }
    }

    //***************************************************************************
    /// Recursive case: check Index against this->index(), otherwise defer.
    //***************************************************************************
    template <typename TVisitor, size_t Index, size_t Index2, size_t... Rest>
    void do_visitor_at(TVisitor& visitor, etl::index_sequence<Index, Index2, Rest...>)
    {
      if (Index == index())
      {
        visitor.visit(etl::get<Index>(*this));
      }
      else
      {
        do_visitor_at(visitor, etl::index_sequence<Index2, Rest...>{});
      }
    }

    //***************************************************************************
    /// Recursive case: check Index against this->index(), otherwise defer.
    //***************************************************************************
    template <typename TVisitor, size_t Index, size_t Index2, size_t... Rest>
    void do_visitor_at(TVisitor& visitor, etl::index_sequence<Index, Index2, Rest...>) const
    {
      if (Index == index())
      {
        visitor.visit(etl::get<Index>(*this));
      }
      else
      {
        do_visitor_at(visitor, etl::index_sequence<Index2, Rest...>{});
      }
    }
  #endif

  #if ETL_USING_CPP17 && !defined(ETL_VARIANT_FORCE_CPP11)
    //***************************************************************************
    /// Call the relevant visitor by attempting each one.
    //***************************************************************************
    template <typename TVisitor, size_t... I>
    void do_operator(TVisitor& visitor, etl::index_sequence<I...>)
    {
      (attempt_operator<I>(visitor) || ...);
    }

    //***************************************************************************
    /// Call the relevant visitor by attempting each one.
    //***************************************************************************
    template <typename TVisitor, size_t... I>
    void do_operator(TVisitor& visitor, etl::index_sequence<I...>) const
    {
      (attempt_operator<I>(visitor) || ...);
    }

    //***************************************************************************
    /// Attempt to call a visitor.
    //***************************************************************************
    template <size_t Index, typename TVisitor>
    bool attempt_operator(TVisitor& visitor)
    {
      if (Index == index())
      {
        auto& v = etl::get<Index>(*this);
        visitor(v);
        return true;
      }
      else
      {
        return false;
      }
    }

    //***************************************************************************
    /// Attempt to call a visitor.
    //***************************************************************************
    template <size_t Index, typename TVisitor>
    bool attempt_operator(TVisitor& visitor) const
    {
      if (Index == index())
      {
        auto& v = etl::get<Index>(*this);
        visitor(v);
        return true;
      }
      else
      {
        return false;
      }
    }

  #else

    //***************************************************************************
    /// Call the relevant visitor.
    //***************************************************************************
    template <size_t NTypes, typename TVisitor>
    void do_operator(TVisitor& visitor)
    {
      do_operator_at(visitor, etl::make_index_sequence<NTypes>{});
    }

    //***************************************************************************
    /// Call the relevant visitor.
    //***************************************************************************
    template <size_t NTypes, typename TVisitor>
    void do_operator(TVisitor& visitor) const
    {
      do_operator_at(visitor, etl::make_index_sequence<NTypes>{});
    }

    //***************************************************************************
    /// Base case: exactly one index remains.
    /// Check Index against this->index() to see if it's actually the match.
    //***************************************************************************
    template <typename TVisitor, size_t Index>
    void do_operator_at(TVisitor& visitor, etl::index_sequence<Index>)
    {
      if (Index == index())
      {
        visitor(etl::get<Index>(*this));
      }
    }

    template <typename TVisitor, size_t Index>
    void do_operator_at(TVisitor& visitor, etl::index_sequence<Index>) const
    {
      if (Index == index())
      {
        visitor(etl::get<Index>(*this));
      }
    }

    //***************************************************************************
    /// Recursive case: check Index against this->index(), otherwise defer.
    //***************************************************************************
    template <typename TVisitor, size_t Index, size_t Index2, size_t... Rest>
    void do_operator_at(TVisitor& visitor, etl::index_sequence<Index, Index2, Rest...>)
    {
      if (Index == index())
      {
        visitor(etl::get<Index>(*this));
      }
      else
      {
        do_operator_at(visitor, etl::index_sequence<Index2, Rest...>{});
      }
    }

    //***************************************************************************
    /// Recursive case: check Index against this->index(), otherwise defer.
    //***************************************************************************
    template <typename TVisitor, size_t Index, size_t Index2, size_t... Rest>
    void do_operator_at(TVisitor& visitor, etl::index_sequence<Index, Index2, Rest...>) const
    {
      if (Index == index())
      {
        visitor(etl::get<Index>(*this));
      }
      else
      {
        do_operator_at(visitor, etl::index_sequence<Index2, Rest...>{});
      }
    }
  #endif

    //***************************************************************************
    /// Get a reference to the stored value by index.
    /// For trivially destructible types, accesses the variadic_union directly.
    /// For non-trivially destructible types, uses pointer cast on uninitialized_buffer.
    //***************************************************************************
    template <size_t Index>
    ETL_CONSTEXPR14 type_from_index<Index>& get_value() ETL_NOEXCEPT
    {
      return get_value_impl<Index>(etl::integral_constant<bool, Is_Trivially_Destructible_Suite>{});
    }

    template <size_t Index>
    constexpr const type_from_index<Index>& get_value() const ETL_NOEXCEPT
    {
      return get_value_impl<Index>(etl::integral_constant<bool, Is_Trivially_Destructible_Suite>{});
    }

    // Trivially destructible: use variadic_union accessor
    template <size_t Index>
    ETL_CONSTEXPR14 type_from_index<Index>& get_value_impl(etl::integral_constant<bool, true>) ETL_NOEXCEPT
    {
      return private_variant::variadic_union_get<Index>(data);
    }

    template <size_t Index>
    constexpr const type_from_index<Index>& get_value_impl(etl::integral_constant<bool, true>) const ETL_NOEXCEPT
    {
      return private_variant::variadic_union_get<Index>(data);
    }

    // Non-trivially destructible: use pointer cast on uninitialized_buffer
    template <size_t Index>
    ETL_CONSTEXPR14 type_from_index<Index>& get_value_impl(etl::integral_constant<bool, false>) ETL_NOEXCEPT
    {
      return *static_cast<type_from_index<Index>*>(data);
    }

    template <size_t Index>
    ETL_CONSTEXPR14 const type_from_index<Index>& get_value_impl(etl::integral_constant<bool, false>) const ETL_NOEXCEPT
    {
      return *static_cast<const type_from_index<Index>*>(data);
    }

    //***************************************************************************
    /// Get a pointer to the stored value by type.
    //***************************************************************************
    template <typename T>
    ETL_CONSTEXPR14 T* get_value_ptr() ETL_NOEXCEPT
    {
      return get_value_ptr_impl<T>(etl::integral_constant<bool, Is_Trivially_Destructible_Suite>{});
    }

    template <typename T>
    constexpr const T* get_value_ptr() const ETL_NOEXCEPT
    {
      return get_value_ptr_impl<T>(etl::integral_constant<bool, Is_Trivially_Destructible_Suite>{});
    }

    // Trivially destructible: use variadic_union accessor
    template <typename T>
    ETL_CONSTEXPR14 T* get_value_ptr_impl(etl::integral_constant<bool, true>) ETL_NOEXCEPT
    {
      return &private_variant::variadic_union_get<index_of_type<T>::value>(data);
    }

    template <typename T>
    constexpr const T* get_value_ptr_impl(etl::integral_constant<bool, true>) const ETL_NOEXCEPT
    {
      return &private_variant::variadic_union_get<index_of_type<T>::value>(data);
    }

    // Non-trivially destructible: use pointer cast on uninitialized_buffer
    template <typename T>
    ETL_CONSTEXPR14 T* get_value_ptr_impl(etl::integral_constant<bool, false>) ETL_NOEXCEPT
    {
      return static_cast<T*>(data);
    }

    template <typename T>
    ETL_CONSTEXPR14 const T* get_value_ptr_impl(etl::integral_constant<bool, false>) const ETL_NOEXCEPT
    {
      return static_cast<const T*>(data);
    }

    // data and type_id are inherited from base_type.
    // operation is inherited only for non-trivially destructible variants.
  };

  namespace private_variant
  {
    //***************************************************************************
    /// is_same_type_in.
    /// Checks if specified type T is at specified index in given type list
    //***************************************************************************
    template <typename T, typename T0, typename T1, typename... Ts>
    typename etl::enable_if_t<etl::is_same<T, T0>::value, bool> ETL_CONSTEXPR14 is_same_type_in(size_t index) ETL_NOEXCEPT;

    template <typename T, typename T0>
    typename etl::enable_if_t<etl::is_same<T, T0>::value, bool> ETL_CONSTEXPR14 is_same_type_in(size_t index) ETL_NOEXCEPT;

    template <typename T, typename T0, typename T1, typename... Ts>
    typename etl::enable_if_t<!etl::is_same<T, T0>::value, bool> ETL_CONSTEXPR14 is_same_type_in(size_t index) ETL_NOEXCEPT;

    template <typename T, typename T0>
    typename etl::enable_if_t<!etl::is_same<T, T0>::value, bool> ETL_CONSTEXPR14 is_same_type_in(size_t index) ETL_NOEXCEPT;

    template <typename T, typename T0, typename T1, typename... Ts>
    typename etl::enable_if_t<etl::is_same<T, T0>::value, bool> ETL_CONSTEXPR14 is_same_type_in(size_t index) ETL_NOEXCEPT
    {
      if (index == 0)
      {
        return true;
      }
      else
      {
        return is_same_type_in<T, T1, Ts...>(index - 1);
      }
    }

    template <typename T, typename T0>
    typename etl::enable_if_t<etl::is_same<T, T0>::value, bool> ETL_CONSTEXPR14 is_same_type_in(size_t index) ETL_NOEXCEPT
    {
      return index == 0;
    }

    template <typename T, typename T0, typename T1, typename... Ts>
    typename etl::enable_if_t<!etl::is_same<T, T0>::value, bool> ETL_CONSTEXPR14 is_same_type_in(size_t index) ETL_NOEXCEPT
    {
      if (index == 0)
      {
        return false;
      }
      else
      {
        return is_same_type_in<T, T1, Ts...>(index - 1);
      }
    }

    template <typename T, typename T0>
    typename etl::enable_if_t<!etl::is_same<T, T0>::value, bool> ETL_CONSTEXPR14 is_same_type_in(size_t) ETL_NOEXCEPT
    {
      return false;
    }
  } // namespace private_variant

  //***************************************************************************
  /// Checks if the variant v holds the alternative T.
  //***************************************************************************
  template <typename T, typename... TTypes>
  ETL_CONSTEXPR14 bool holds_alternative(const etl::variant<TTypes...>& v) ETL_NOEXCEPT
  {
    return private_variant::is_same_type_in<T, TTypes...>(v.index());
  }

  //***************************************************************************
  /// Checks if the variant v holds the alternative Index.
  //***************************************************************************
  template <size_t Index, typename... TTypes>
  ETL_CONSTEXPR14 bool holds_alternative(const etl::variant<TTypes...>& v) ETL_NOEXCEPT
  {
    return (Index == v.index());
  }

  //***************************************************************************
  /// Checks if the variant v holds the alternative Index. (Runtime)
  //***************************************************************************
  template <typename... TTypes>
  ETL_CONSTEXPR14 bool holds_alternative(size_t index, const etl::variant<TTypes...>& v) ETL_NOEXCEPT
  {
    return (index == v.index());
  }

  //***************************************************************************
  /// get
  //***************************************************************************
  template <size_t Index, typename... TTypes>
  ETL_CONSTEXPR14 etl::variant_alternative_t<Index, etl::variant<TTypes...> >& get(etl::variant<TTypes...>& v)
  {
  #if ETL_USING_CPP17 && !defined(ETL_VARIANT_FORCE_CPP11)
    static_assert(Index < sizeof...(TTypes), "Index out of range");
  #endif

    ETL_ASSERT(Index == v.index(), ETL_ERROR(etl::variant_incorrect_type_exception));

    return v.template get_value<Index>();
  }

  //***********************************
  template <size_t Index, typename... TTypes>
  ETL_CONSTEXPR14 etl::variant_alternative_t<Index, etl::variant<TTypes...> >&& get(etl::variant<TTypes...>&& v)
  {
  #if ETL_USING_CPP17 && !defined(ETL_VARIANT_FORCE_CPP11)
    static_assert(Index < sizeof...(TTypes), "Index out of range");
  #endif

    ETL_ASSERT(Index == v.index(), ETL_ERROR(etl::variant_incorrect_type_exception));

    return etl::move(v.template get_value<Index>());
  }

  //***********************************
  template <size_t Index, typename... TTypes>
  ETL_CONSTEXPR14 const etl::variant_alternative_t<Index, const etl::variant<TTypes...> >& get(const etl::variant<TTypes...>& v)
  {
  #if ETL_USING_CPP17 && !defined(ETL_VARIANT_FORCE_CPP11)
    static_assert(Index < sizeof...(TTypes), "Index out of range");
  #endif

    ETL_ASSERT(Index == v.index(), ETL_ERROR(etl::variant_incorrect_type_exception));

    return v.template get_value<Index>();
  }

  //***********************************
  template <size_t Index, typename... TTypes>
  ETL_CONSTEXPR14 const etl::variant_alternative_t<Index, const etl::variant<TTypes...> >&& get(const etl::variant<TTypes...>&& v)
  {
  #if ETL_USING_CPP17 & !defined(ETL_VARIANT_FORCE_CPP11)
    static_assert(Index < sizeof...(TTypes), "Index out of range");
  #endif

    ETL_ASSERT(Index == v.index(), ETL_ERROR(etl::variant_incorrect_type_exception));

    return etl::move(v.template get_value<Index>());
  }

  //***********************************
  template <typename T, typename... TTypes>
  ETL_CONSTEXPR14 T& get(etl::variant<TTypes...>& v)
  {
    ETL_ASSERT((private_variant::is_same_type_in<T, TTypes...>(v.index())), ETL_ERROR(etl::variant_incorrect_type_exception));

    return *v.template get_value_ptr<T>();
  }

  //***********************************
  template <typename T, typename... TTypes>
  ETL_CONSTEXPR14 T&& get(etl::variant<TTypes...>&& v)
  {
    ETL_ASSERT((private_variant::is_same_type_in<T, TTypes...>(v.index())), ETL_ERROR(etl::variant_incorrect_type_exception));

    return etl::move(*v.template get_value_ptr<T>());
  }

  //***********************************
  template <typename T, typename... TTypes>
  ETL_CONSTEXPR14 const T& get(const etl::variant<TTypes...>& v)
  {
    ETL_ASSERT((private_variant::is_same_type_in<T, TTypes...>(v.index())), ETL_ERROR(etl::variant_incorrect_type_exception));

    return *v.template get_value_ptr<T>();
  }

  //***********************************
  template <typename T, typename... TTypes>
  ETL_CONSTEXPR14 const T&& get(const etl::variant<TTypes...>&& v)
  {
    ETL_ASSERT((private_variant::is_same_type_in<T, TTypes...>(v.index())), ETL_ERROR(etl::variant_incorrect_type_exception));

    return etl::move(*v.template get_value_ptr<T>());
  }

  //***************************************************************************
  /// get_if
  //***************************************************************************
  template < size_t Index, typename... TTypes >
  ETL_CONSTEXPR14 etl::add_pointer_t<etl::variant_alternative_t<Index, etl::variant<TTypes...> > > get_if(etl::variant<TTypes...>* pv) ETL_NOEXCEPT
  {
    if ((pv != nullptr) && (pv->index() == Index))
    {
      return &etl::get<Index>(*pv);
    }
    else
    {
      return nullptr;
    }
  }

  //***********************************
  template < size_t Index, typename... TTypes >
  ETL_CONSTEXPR14 etl::add_pointer_t<const etl::variant_alternative_t<Index, etl::variant<TTypes...> > > get_if(const etl::variant<TTypes...>* pv)
    ETL_NOEXCEPT
  {
    if ((pv != nullptr) && (pv->index() == Index))
    {
      return &etl::get<Index>(*pv);
    }
    else
    {
      return nullptr;
    }
  }

  //***********************************
  template < class T, typename... TTypes >
  ETL_CONSTEXPR14 etl::add_pointer_t<T> get_if(etl::variant<TTypes...>* pv) ETL_NOEXCEPT
  {
    if ((pv != nullptr) && (private_variant::is_same_type_in<T, TTypes...>(pv->index())))
    {
      return pv->template get_value_ptr<T>();
    }
    else
    {
      return nullptr;
    }
  }

  //***********************************
  template < typename T, typename... TTypes >
  ETL_CONSTEXPR14 etl::add_pointer_t<const T> get_if(const etl::variant<TTypes...>* pv) ETL_NOEXCEPT
  {
    if ((pv != nullptr) && (private_variant::is_same_type_in<T, TTypes...>(pv->index())))
    {
      return pv->template get_value_ptr<T>();
    }
    else
    {
      return nullptr;
    }
  }

  //***************************************************************************
  /// swap
  //***************************************************************************
  template <typename... TTypes>
  void swap(etl::variant<TTypes...>& lhs, etl::variant<TTypes...>& rhs)
  {
    lhs.swap(rhs);
  }

  //***************************************************************************
  /// variant_size
  //***************************************************************************
  template <typename T>
  struct variant_size;

  template <typename... TTypes>
  struct variant_size<etl::variant<TTypes...> > : etl::integral_constant<size_t, sizeof...(TTypes)>
  {
  };

  template <typename T>
  struct variant_size<const T> : etl::integral_constant<size_t, variant_size<T>::value>
  {
  };

  #if ETL_USING_CPP17
  template <typename... TTypes>
  inline constexpr size_t variant_size_v = variant_size<TTypes...>::value;
  #endif

  //***************************************************************************
  /// visit
  //***************************************************************************
  namespace private_variant
  {
    template <typename TReturn, typename TCallable, typename TVariant, size_t tIndex, typename TNext, typename... TVariants>
    static ETL_CONSTEXPR14 TReturn do_visit_single(TCallable&& f, TVariant&& v, TNext&&, TVariants&&... vs);

    //***************************************************************************
    /// Dummy-struct used to indicate that the return type should be auto-deduced
    /// from the callable object and the alternatives in the variants passed to
    /// a visit. Should never explicitly be used by an user.
    //***************************************************************************
    struct visit_auto_return
    {
    };

    //***************************************************************************
    /// Deduces return type of a call to TCallable with arguments Ts.
    /// A lite version of std::invoke_result.
    //***************************************************************************
    template <typename TCallable, typename... Ts>
    struct single_visit_result_type
    {
      using type = decltype(declval<TCallable>()(declval<Ts>()...));
    };

    template <typename TCallable, typename... Ts>
    using single_visit_result_type_t = typename single_visit_result_type<TCallable, Ts...>::type;

    //***************************************************************************
    /// Used to copy r/l value reference qualifier from a variant type to an
    /// element.
    //***************************************************************************
    template <typename TVar, typename T>
    using rlref_copy = conditional_t<is_reference<TVar>::value, T&, T&&>;

    //***************************************************************************
    /// Evaluates all permutations of calls to a callable object that can be done
    /// based upon the variants input. Need a `index_sequence<...>` as second
    /// argument that contains all possible indices of the first following variant.
    /// The first argument is essentially a `single_visit_result_type`-prototype
    /// in which every recursive instantiation of `visit_result_helper` appends
    /// more elements and give it a pass through `common_type_t`.
    //***************************************************************************
    template <template <typename...> class, typename...>
    struct visit_result_helper;

    template <template <typename...> class TToInject, size_t... tAltIndices, typename TCur>
    struct visit_result_helper<TToInject, index_sequence<tAltIndices...>, TCur>
    {
      template <size_t tIndex>
      using var_type = rlref_copy<TCur, variant_alternative_t<tIndex, remove_reference_t<TCur> > >;

      using type = common_type_t<TToInject<var_type<tAltIndices> >...>;
    };

    template <template <typename...> class TToInject, size_t... tAltIndices, typename TCur, typename TNext, typename... TVarRest>
    struct visit_result_helper<TToInject, index_sequence<tAltIndices...>, TCur, TNext, TVarRest...>
    {
      template <size_t tIndex>
      using var_type = rlref_copy<TCur, variant_alternative_t<tIndex, remove_reference_t<TCur> > >;

      template <size_t tIndex>
      struct next_inject_wrap
      {
        template <typename... TNextInj>
        using next_inject = TToInject<var_type<tIndex>, TNextInj...>;
        using recursive_result =
          typename visit_result_helper<next_inject, make_index_sequence<variant_size<remove_reference_t<TNext> >::value>, TNext, TVarRest...>::type;
      };

      using type = common_type_t<typename next_inject_wrap<tAltIndices>::recursive_result...>;
    };

    //***************************************************************************
    /// Generates the result type for visit by applying 'common_type' on the return
    /// type from calls to function object with all possible permutations of variant
    /// alternatives. Shortcuts to first argument unless it is 'visit_auto_return'.
    //***************************************************************************
    template <typename TReturn, typename...>
    struct visit_result
    {
      using type = TReturn;
    };

    template <typename TCallable, typename T1, typename... Ts>
    struct visit_result<visit_auto_return, TCallable, T1, Ts...>
    {
      // bind TCallable to the first argument in this variadic alias.
      template <typename... Ts2>
      using single_res = single_visit_result_type_t<TCallable, Ts2...>;
      using type       = typename visit_result_helper<single_res, make_index_sequence<variant_size<remove_reference_t<T1> >::value>, T1, Ts...>::type;
    };

    template <typename... Ts>
    using visit_result_t = typename visit_result<Ts...>::type;

    //***************************************************************************
    /// Makes a call to TCallable using tIndex alternative to the variant.
    /// Instantiated as function pointer in the `do_visit` function.
    //***************************************************************************
    template <typename TReturn, typename TCallable, typename TVariant, size_t tIndex>
    constexpr TReturn do_visit_single(TCallable&& f, TVariant&& v)
    {
      return static_cast<TCallable&&>(f)(etl::get<tIndex>(static_cast<TVariant&&>(v)));
    }

    //***************************************************************************
    /// Recursive dispatch: compares the runtime index against each candidate in
    /// turn and calls do_visit_single directly - no function-pointer table.
    /// Base case: exactly one index remains, so it's assumed to be the match
    /// (the ETL_ASSERT in do_visit guarantees v.index() is valid).
    //***************************************************************************
    template <typename TReturn, typename TCallable, typename TVariant, size_t tIndex, typename... TVarRest>
    static ETL_CONSTEXPR14 TReturn do_visit_at(TCallable&& f, TVariant&& v, index_sequence<tIndex>, TVarRest&&... variants)
    {
      return do_visit_single<TReturn, TCallable, TVariant, tIndex, TVarRest...>(static_cast<TCallable&&>(f), static_cast<TVariant&&>(v),
                                                                                static_cast<TVarRest&&>(variants)...);
    }

    //***************************************************************************
    /// Recursive case: check tIndex against v.index(), otherwise defer to the
    /// rest of the sequence.
    //***************************************************************************
    template <typename TReturn, typename TCallable, typename TVariant, size_t tIndex, size_t tIndex2, size_t... tRest, typename... TVarRest>
    static ETL_CONSTEXPR14 TReturn do_visit_at(TCallable&& f, TVariant&& v, index_sequence<tIndex, tIndex2, tRest...>, TVarRest&&... variants)
    {
      if (v.index() == tIndex)
      {
        return do_visit_single<TReturn, TCallable, TVariant, tIndex, TVarRest...>(static_cast<TCallable&&>(f), static_cast<TVariant&&>(v),
                                                                                  static_cast<TVarRest&&>(variants)...);
      }
      else
      {
        return do_visit_at<TReturn, TCallable, TVariant>(static_cast<TCallable&&>(f), static_cast<TVariant&&>(v), index_sequence<tIndex2, tRest...>{},
                                                         static_cast<TVarRest&&>(variants)...);
      }
    }

    //***************************************************************************
    /// Dispatch current variant into recursive calls to dispatch the rest.
    //***************************************************************************
    template <typename TReturn, typename TCallable, typename TVariant, size_t... tIndices, typename... TVarRest>
    static ETL_CONSTEXPR14 TReturn do_visit(TCallable&& f, TVariant&& v, index_sequence<tIndices...> seq, TVarRest&&... variants)
    {
      ETL_ASSERT(!v.valueless_by_exception(), ETL_ERROR(bad_variant_access));

      return do_visit_at<TReturn, TCallable, TVariant>(static_cast<TCallable&&>(f), static_cast<TVariant&&>(v), seq,
                                                       static_cast<TVarRest&&>(variants)...);
    }

    //***************************************************************************
    ///
    //***************************************************************************
    template <typename TReturn, typename TCallable, typename TVariant, typename... TVs>
    static ETL_CONSTEXPR14 TReturn visit(TCallable&& f, TVariant&& v, TVs&&... vs)
    {
      constexpr size_t variants = etl::variant_size<typename remove_reference<TVariant>::type>::value;
      return do_visit<TReturn>(static_cast<TCallable&&>(f), static_cast<TVariant&&>(v), make_index_sequence<variants>{}, static_cast<TVs&&>(vs)...);
    }

    //***************************************************************************
    /// Allows constexpr operation in c++14, otherwise acts like a lambda to
    /// bind a variant "get" to an argument for "TCallable".
    //***************************************************************************
    template <typename TReturn, typename TCallable, typename TVariant, size_t tIndex>
    class constexpr_visit_closure
    {
      add_pointer_t<TCallable> callable_;
      add_pointer_t<TVariant>  variant_;

    public:

      constexpr constexpr_visit_closure(TCallable&& c, TVariant&& v)
        : callable_(&c)
        , variant_(&v)
      {
      }

      template <typename... Ts>
      ETL_CONSTEXPR14 TReturn operator()(Ts&&... args) const
      {
        return static_cast<TCallable&&>(*callable_)(get<tIndex>(static_cast<TVariant&&>(*variant_)), static_cast<Ts&&>(args)...);
      }
    };

    template <typename TReturn, typename TCallable, typename TVariant, size_t tIndex, typename TNext, typename... TVariants>
    static ETL_CONSTEXPR14 TReturn do_visit_single(TCallable&& f, TVariant&& v, TNext&& next, TVariants&&... vs)
    {
      return private_variant::visit<TReturn>(
        constexpr_visit_closure<TReturn, TCallable, TVariant, tIndex>(static_cast<TCallable&&>(f), static_cast<TVariant&&>(v)),
        static_cast<TNext&&>(next), static_cast<TVariants&&>(vs)...);
    }

  } // namespace private_variant

  //***************************************************************************
  /// C++11/14 compatible etl::visit for etl::variant. Supports both c++17
  /// "auto return type" signature and c++20 explicit template return type.
  //***************************************************************************
  template <typename TReturn        = private_variant::visit_auto_return, typename... TVariants, typename TCallable,
            typename TDeducedReturn = private_variant::visit_result_t<TReturn, TCallable, TVariants...> >
  static ETL_CONSTEXPR14 TDeducedReturn visit(TCallable&& f, TVariants&&... vs)
  {
    return private_variant::visit<TDeducedReturn>(static_cast<TCallable&&>(f), static_cast<TVariants&&>(vs)...);
  }

  namespace private_variant
  {
    //***************************************************************************
    /// C++11 compatible visitor function for testing variant equality.
    /// Assumes that the two variants are already known to contain the same type.
    //***************************************************************************
    template <typename TVariant>
    struct equality_visitor
    {
      equality_visitor(const TVariant& rhs_)
        : rhs(rhs_)
      {
      }

      template <typename TValue>
      bool operator()(const TValue& lhs_downcasted)
      {
        return lhs_downcasted == etl::get<TValue>(rhs);
      }

      const TVariant& rhs;
    };

    //***************************************************************************
    /// C++11 compatible visitor function for testing variant '<' (less than).
    /// Assumes that the two variants are already known to contain the same type.
    //***************************************************************************
    template <typename TVariant>
    struct less_than_visitor
    {
      less_than_visitor(const TVariant& rhs_)
        : rhs(rhs_)
      {
      }

      template <typename TValue>
      bool operator()(const TValue& lhs_downcasted)
      {
        return lhs_downcasted < etl::get<TValue>(rhs);
      }

      const TVariant& rhs;
    };
  } // namespace private_variant

  //***************************************************************************
  /// Checks if the variants are equal.
  /// https://en.cppreference.com/w/cpp/utility/variant/operator_cmp
  //***************************************************************************
  template <typename... TTypes>
  ETL_CONSTEXPR14 bool operator==(const etl::variant<TTypes...>& lhs, const etl::variant<TTypes...>& rhs)
  {
    // If both variants are valueless, they are considered equal
    if (lhs.valueless_by_exception() && rhs.valueless_by_exception())
    {
      return true;
    }

    // If one variant is valueless and the other is not, they are not equal
    if (lhs.valueless_by_exception() || rhs.valueless_by_exception())
    {
      return false;
    }

    // If variants have different types, they are not equal
    if (lhs.index() != rhs.index())
    {
      return false;
    }

    // Variants have the same type, apply the equality operator for the contained values
    private_variant::equality_visitor<etl::variant<TTypes...> > visitor(rhs);

    return etl::visit(visitor, lhs);
  }

  //***************************************************************************
  /// Checks if the variants not equal.
  /// https://en.cppreference.com/w/cpp/utility/variant/operator_cmp
  //***************************************************************************
  template <typename... TTypes>
  ETL_CONSTEXPR14 bool operator!=(const etl::variant<TTypes...>& lhs, const etl::variant<TTypes...>& rhs)
  {
    return !(lhs == rhs);
  }

  //***************************************************************************
  /// Checks if the lhs variant is less than rhs.
  /// https://en.cppreference.com/w/cpp/utility/variant/operator_cmp
  //***************************************************************************
  template <typename... TTypes>
  ETL_CONSTEXPR14 bool operator<(const etl::variant<TTypes...>& lhs, const etl::variant<TTypes...>& rhs)
  {
    // If both variants are valueless, they are considered equal, so not less than
    if (lhs.valueless_by_exception() && rhs.valueless_by_exception())
    {
      return false;
    }

    // A valueless variant is always less than a variant with a value
    if (lhs.valueless_by_exception())
    {
      return true;
    }

    // A variant with a value is never less than a valueless variant
    if (rhs.valueless_by_exception())
    {
      return false;
    }

    // If variants have different types, compare the type index
    if (lhs.index() != rhs.index())
    {
      return lhs.index() < rhs.index();
    }

    // Variants have the same type, apply the less than operator for the contained values
    private_variant::less_than_visitor<etl::variant<TTypes...> > visitor(rhs);

    return etl::visit(visitor, lhs);
  }

  //***************************************************************************
  /// Checks if the lhs variant is greater than rhs.
  /// https://en.cppreference.com/w/cpp/utility/variant/operator_cmp
  //***************************************************************************
  template <typename... TTypes>
  ETL_CONSTEXPR14 bool operator>(const etl::variant<TTypes...>& lhs, const etl::variant<TTypes...>& rhs)
  {
    return (rhs < lhs);
  }

  //***************************************************************************
  /// Checks if the lhs variant is less than or equal to rhs.
  /// https://en.cppreference.com/w/cpp/utility/variant/operator_cmp
  //***************************************************************************
  template <typename... TTypes>
  ETL_CONSTEXPR14 bool operator<=(const etl::variant<TTypes...>& lhs, const etl::variant<TTypes...>& rhs)
  {
    return !(lhs > rhs);
  }

  //***************************************************************************
  /// Checks if the lhs variant is greater than or equal to rhs.
  /// https://en.cppreference.com/w/cpp/utility/variant/operator_cmp
  //***************************************************************************
  template <typename... TTypes>
  ETL_CONSTEXPR14 bool operator>=(const etl::variant<TTypes...>& lhs, const etl::variant<TTypes...>& rhs)
  {
    return !(lhs < rhs);
  }

  namespace private_variant
  {
  #if ETL_USING_CPP20 && ETL_USING_STL && !(defined(ETL_DEVELOPMENT_OS_APPLE) && defined(ETL_COMPILER_CLANG))
    //***************************************************************************
    /// C++20 compatible visitor function for testing variant '<=>'.
    /// Assumes that the two variants are already known to contain the same type.
    //***************************************************************************
    template <typename TVariant>
    struct compare_visitor
    {
      compare_visitor(const TVariant& rhs_)
        : rhs(rhs_)
      {
      }

      template <typename TValue>
      std::strong_ordering operator()(const TValue& lhs_downcasted)
      {
        return lhs_downcasted <=> etl::get<TValue>(rhs);
      }

      const TVariant& rhs;
    };
  #endif
  } // namespace private_variant

  //***************************************************************************
  /// Defines the 'spaceship' <=> operator for comparing variants.
  /// Only defined if using C++20 and STL.
  /// https://en.cppreference.com/w/cpp/utility/variant/operator_cmp
  //***************************************************************************
  #if ETL_USING_CPP20 && ETL_USING_STL && !(defined(ETL_DEVELOPMENT_OS_APPLE) && defined(ETL_COMPILER_CLANG))
  template <typename... TTypes>
  ETL_CONSTEXPR14 std::common_comparison_category_t<std::compare_three_way_result_t<TTypes>...> operator<=>(const etl::variant<TTypes...>& lhs,
                                                                                                      const etl::variant<TTypes...>& rhs)
  {
    if (lhs.valueless_by_exception() && rhs.valueless_by_exception())
    {
      return std::strong_ordering::equal;
    }
    else if (lhs.valueless_by_exception())
    {
      return std::strong_ordering::less;
    }
    else if (rhs.valueless_by_exception())
    {
      return std::strong_ordering::greater;
    }
    else if (lhs.index() != rhs.index())
    {
      return lhs.index() <=> rhs.index();
    }
    else
    {
      // Variants have the same type, apply the equality operator for the contained values
      private_variant::compare_visitor<etl::variant<TTypes...> > visitor(rhs);

      return etl::visit(visitor, lhs);
    }
  }
  #endif

  //***************************************************************************
  /// Helper to turn etl::type_list<TTypes...> into etl::variant<TTypes...>
  template <typename TList>
  struct variant_from_type_list;

  template <typename... TTypes>
  struct variant_from_type_list<etl::type_list<TTypes...> >
  {
    using type = etl::variant<TTypes...>;
  };

  template <typename TTypeList>
  using variant_from_type_list_t = typename variant_from_type_list<TTypeList>::type;
} // namespace etl
#endif
