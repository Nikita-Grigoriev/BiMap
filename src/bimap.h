#pragma once

#include <cstddef>
#include <functional>
#include <iostream>
#include <iterator>
#include <type_traits>

namespace ct {

template <typename, typename, typename, typename>
class Bimap;

namespace detail {

enum class InsertPlace {
  LEFT,
  RIGHT
};

struct LeftTag;
struct RightTag;

template <typename Tag>
struct BaseNode {
  BaseNode* _parent = nullptr;
  BaseNode* _left = nullptr;
  BaseNode* _right = nullptr;
};

struct CoreNode
    : BaseNode<LeftTag>
    , BaseNode<RightTag> {};

template <typename TLeft, typename TRight>
struct MapNode : CoreNode {
  MapNode(const TLeft& l, const TRight& r)
      : _left_element(l)
      , _right_element(r) {}

  MapNode(const TLeft& l, TRight&& r)
      : _left_element(l)
      , _right_element(std::move(r)) {}

  MapNode(TLeft&& l, const TRight& r)
      : _left_element(std::move(l))
      , _right_element(r) {}

  MapNode(TLeft&& l, TRight&& r)
      : _left_element(std::move(l))
      , _right_element(std::move(r)) {}

private:
  template <typename, typename, typename, typename>
  friend class ::ct::Bimap;

  TLeft _left_element;
  TRight _right_element;
};

template <typename U, typename Left, typename Right>
using reverse_type = std::conditional_t<std::is_same_v<U, Left>, Right, Left>;
template <typename U>
using reverse_tag = std::conditional_t<std::is_same_v<U, detail::LeftTag>, detail::RightTag, detail::LeftTag>;
template <typename Tag, typename CompareLeft, typename CompareRight>
using compare_type = std::conditional_t<std::is_same_v<Tag, detail::LeftTag>, CompareLeft, CompareRight>;

} // namespace detail

template <
    typename TLeft,
    typename TRight,
    typename CompareLeft = std::less<TLeft>,
    typename CompareRight = std::less<TRight>>
class Bimap {
public:
  using Left = TLeft;
  using Right = TRight;

  using BaseLeft = detail::BaseNode<detail::LeftTag>;
  using BaseRight = detail::BaseNode<detail::RightTag>;
  using CoreNode = detail::CoreNode;
  using MapNode = detail::MapNode<Left, Right>;

  template <typename U, typename TypeTag>
  struct Iterator {
  public:
    using iterator_category = std::bidirectional_iterator_tag;
    using value_type = U;
    using difference_type = std::ptrdiff_t;
    using pointer = const U*;
    using reference = const U&;

    Iterator(detail::BaseNode<TypeTag>* element)
        : _el(element) {}

    Iterator() noexcept
        : _el(nullptr) {}

    bool operator==(const Iterator& other) const noexcept {
      return _el == other._el;
    }

    bool operator!=(const Iterator& other) const noexcept {
      return _el != other._el;
    }

    reference operator*() const noexcept {
      if constexpr (std::is_same_v<TypeTag, detail::LeftTag>) {
        return static_cast<MapNode*>(_el)->_left_element;
      } else {
        return static_cast<MapNode*>(_el)->_right_element;
      }
    }

    pointer operator->() const noexcept {
      return &operator*();
    }

    Iterator& operator++() noexcept {
      if (_el->_right != nullptr) {
        _el = _el->_right;
        while (_el->_left != nullptr) {
          _el = _el->_left;
        }
      } else {
        detail::BaseNode<TypeTag>* tmp = _el->_parent;
        while (_el == tmp->_right) {
          _el = tmp;
          tmp = tmp->_parent;
        }
        _el = tmp;
      }
      return *this;
    }

    Iterator operator++(int) noexcept {
      Iterator tmp(*this);
      ++(*this);
      return tmp;
    }

    Iterator& operator--() noexcept {
      if (_el->_left != nullptr) {
        _el = _el->_left;
        while (_el->_right != nullptr) {
          _el = _el->_right;
        }
      } else {
        detail::BaseNode<TypeTag>* tmp = _el->_parent;
        while (_el == tmp->_left) {
          _el = tmp;
          tmp = tmp->_parent;
        }
        _el = tmp;
      }
      return *this;
    }

    Iterator operator--(int) noexcept {
      Iterator tmp(*this);
      --(*this);
      return tmp;
    }

    Iterator<detail::reverse_type<U, Left, Right>, detail::reverse_tag<TypeTag>> flip() const noexcept {
      return Iterator<detail::reverse_type<U, Left, Right>, detail::reverse_tag<TypeTag>>{
          static_cast<detail::BaseNode<detail::reverse_tag<TypeTag>>*>(static_cast<CoreNode*>(_el))
      };
    }

  private:
    friend Bimap;
    detail::BaseNode<TypeTag>* _el;
  };

  using LeftIterator = Iterator<Left, detail::LeftTag>;
  using RightIterator = Iterator<Right, detail::RightTag>;

public:
  Bimap(CompareLeft compare_left = CompareLeft(), CompareRight compare_right = CompareRight())
      : _left_compare(std::move(compare_left))
      , _right_compare(std::move(compare_right)) {}

  Bimap(const Bimap& other)
      : Bimap(other._left_compare, other._right_compare) {
    for (LeftIterator it = other.begin_left(); it != other.end_left(); ++it) {
      insert(*it, *(it.flip()));
    }
  }

  Bimap(Bimap&& other) noexcept
      : _root(other._root)
      , _size(other._size)
      , _left_compare(std::move(other._left_compare))
      , _right_compare(std::move(other._right_compare)) {
    link_pair(as_left(&_root), as_left(&_root)->_left, detail::InsertPlace::LEFT);
    link_pair(as_right(&_root), as_right(&_root)->_left, detail::InsertPlace::LEFT);
    other._size = 0;
    other._root = CoreNode();
  }

  Bimap& operator=(const Bimap& other) {
    if (this == std::addressof(other)) {
      return *this;
    }
    Bimap tmp(other);
    swap(*this, tmp);
    return *this;
  }

  Bimap& operator=(Bimap&& other) noexcept {
    if (this == std::addressof(other)) {
      return *this;
    }
    Bimap tmp(std::move(other));
    swap(*this, tmp);
    return *this;
  }

  ~Bimap() {
    erase_left(begin_left(), end_left());
  }

  friend void swap(Bimap& lhs, Bimap& rhs) noexcept {
    using std::swap;

    auto link_to_parent = [](auto* root) {
      if (root->_left != nullptr) {
        root->_left->_parent = root;
      }
    };

    swap(as_left(&lhs._root)->_left, as_left(&rhs._root)->_left);
    swap(as_right(&lhs._root)->_left, as_right(&rhs._root)->_left);

    link_to_parent(as_left(&lhs._root));
    link_to_parent(as_left(&rhs._root));
    link_to_parent(as_right(&lhs._root));
    link_to_parent(as_right(&rhs._root));

    swap(lhs._left_compare, rhs._left_compare);
    swap(lhs._right_compare, rhs._right_compare);
    swap(lhs._size, rhs._size);
  }

  LeftIterator insert(const Left& left, const Right& right) {
    return insert_impl(left, right);
  }

  LeftIterator insert(const Left& left, Right&& right) {
    return insert_impl(left, std::move(right));
  }

  LeftIterator insert(Left&& left, const Right& right) {
    return insert_impl(std::move(left), right);
  }

  LeftIterator insert(Left&& left, Right&& right) {
    return insert_impl(std::move(left), std::move(right));
  }

  LeftIterator erase_left(LeftIterator it) noexcept {
    LeftIterator next = std::next(it, 1);
    unlink_pair(it, it.flip());
    --_size;
    delete static_cast<MapNode*>(static_cast<CoreNode*>(it._el));
    return next;
  }

  RightIterator erase_right(RightIterator it) noexcept {
    RightIterator next = std::next(it, 1);
    unlink_pair(it.flip(), it);
    --_size;
    delete static_cast<MapNode*>(static_cast<CoreNode*>(it._el));
    return next;
  }

  bool erase_left(const Left& left) {
    LeftIterator it = find_left(left);
    if (it == end_left()) {
      return false;
    }
    erase_left(it);
    return true;
  }

  bool erase_right(const Right& right) {
    RightIterator it = find_right(right);
    if (it == end_right()) {
      return false;
    }
    erase_right(it);
    return true;
  }

  LeftIterator erase_left(LeftIterator first, LeftIterator last) noexcept {
    while (first != last) {
      first = erase_left(first);
    }
    return first;
  }

  RightIterator erase_right(RightIterator first, RightIterator last) noexcept {
    while (first != last) {
      first = erase_right(first);
    }
    return first;
  }

  LeftIterator find_left(const Left& left) const {
    return find<Left, detail::LeftTag>(left);
  }

  RightIterator find_right(const Right& right) const {
    return find<Right, detail::RightTag>(right);
  }

  const Right& at_left(const Left& key) const {
    LeftIterator it = find_left(key);
    if (it == end_left()) {
      throw std::out_of_range("Cannot find key");
    }
    return *(it.flip());
  }

  const Left& at_right(const Right& key) const {
    RightIterator it = find_right(key);
    if (it == end_right()) {
      throw std::out_of_range("Cannot find key");
    }
    return *(it.flip());
  }

  const Right& at_left_or_default(const Left& key)
    requires std::is_default_constructible_v<Right>
  {
    return at_or_default<Left, detail::LeftTag>(key);
  }

  const Left& at_right_or_default(const Right& key)
    requires std::is_default_constructible_v<Left>
  {
    return at_or_default<Right, detail::RightTag>(key);
  }

  LeftIterator lower_bound_left(const Left& left) const {
    return bound<Left, detail::LeftTag, true>(left);
  }

  LeftIterator upper_bound_left(const Left& left) const {
    return bound<Left, detail::LeftTag, false>(left);
  }

  RightIterator lower_bound_right(const Right& right) const {
    return bound<Right, detail::RightTag, true>(right);
  }

  RightIterator upper_bound_right(const Right& right) const {
    return bound<Right, detail::RightTag, false>(right);
  }

  LeftIterator begin_left() const noexcept {
    return begin<Left, detail::LeftTag>(as_left(&_root)->_left);
  }

  LeftIterator end_left() const noexcept {
    return end<Left, detail::LeftTag>();
  }

  RightIterator begin_right() const noexcept {
    return begin<Right, detail::RightTag>(as_right(&_root)->_left);
  }

  RightIterator end_right() const noexcept {
    return end<Right, detail::RightTag>();
  }

  bool empty() const noexcept {
    return _size == 0;
  }

  std::size_t size() const noexcept {
    return _size;
  }

  friend bool operator==(const Bimap& lhs, const Bimap& rhs) {
    auto lhs_it = lhs.begin_left();
    auto rhs_it = rhs.begin_left();
    for (; lhs_it != lhs.end_left() || rhs_it != rhs.end_left(); ++lhs_it, ++rhs_it) {
      if (lhs._left_compare(*lhs_it, *rhs_it) || lhs._left_compare(*rhs_it, *lhs_it) ||
          lhs._right_compare(*(lhs_it.flip()), *(rhs_it.flip())) ||
          lhs._right_compare(*(rhs_it.flip()), *(lhs_it.flip()))) {
        return false;
      }
    }
    return lhs_it == lhs.end_left() && rhs_it == rhs.end_left();
  }

  friend bool operator!=(const Bimap& lhs, const Bimap& rhs) {
    return !(lhs == rhs);
  }

private:
  template <typename U, typename Tag>
  const U& get_el(MapNode* node) const noexcept {
    if constexpr (std::is_same_v<Tag, detail::LeftTag>) {
      return node->_left_element;
    } else {
      return node->_right_element;
    }
  }

  template <typename Type, typename Tag>
  Iterator<Type, Tag> find(const Type& key) const {
    detail::BaseNode<Tag>* current = static_cast<detail::BaseNode<Tag>*>(&_root)->_left;
    while (current != nullptr) {
      const Type& c = get_el<Type, Tag>(as_node(current));
      if (get_comparator<Tag, detail::compare_type<Tag, CompareLeft, CompareRight>>()(key, c)) {
        current = current->_left;
      } else if (get_comparator<Tag, detail::compare_type<Tag, CompareLeft, CompareRight>>()(c, key)) {
        current = current->_right;
      } else {
        return Iterator<Type, Tag>{current};
      }
    }
    return end<Type, Tag>();
  }

  void unlink_pair(LeftIterator l_it, RightIterator r_it) noexcept {
    unlink_element(l_it._el);
    unlink_element(r_it._el);
  }

  template <typename BaseElement>
  void unlink_element(BaseElement* node) noexcept {
    BaseElement* parent = node->_parent;
    BaseElement* new_tree = merge_sons(node->_left, node->_right);
    link_pair(parent, new_tree, parent->_left == node ? detail::InsertPlace::LEFT : detail::InsertPlace::RIGHT);
  }

  // root of (sub)tree -> least_element
  template <typename BaseElement>
  BaseElement* get_least_node(BaseElement* root) noexcept {
    if (root == nullptr) {
      return nullptr;
    }
    while (root->_left != nullptr) {
      root = root->_left;
    }
    return root;
  }

  // left_tree < right_tree
  // merges trees and returns the root of result tree
  template <typename BaseElement>
  BaseElement* merge_sons(BaseElement* left_tree, BaseElement* right_tree) {
    if (right_tree == nullptr) {
      return left_tree;
    }

    if (right_tree->_left == nullptr) {
      right_tree->_parent = nullptr;
      link_pair(right_tree, left_tree, detail::InsertPlace::LEFT);
      return right_tree;
    }

    BaseElement* tmp = get_least_node(right_tree);

    tmp->_parent->_left = nullptr;
    tmp->_parent = nullptr;

    link_pair(tmp, merge_sons(tmp->_right, right_tree), detail::InsertPlace::RIGHT);
    link_pair(tmp, left_tree, detail::InsertPlace::LEFT);

    return tmp;
  }

  template <typename BaseElement, typename Type>
  std::pair<BaseElement*, detail::InsertPlace> find_place(const Type& key) const {
    BaseElement* tmp = static_cast<BaseElement*>(std::addressof(_root))->_left;
    std::pair<BaseElement*, detail::InsertPlace> res = {static_cast<BaseElement*>(&_root), detail::InsertPlace::LEFT};
    bool compare_result_left = false;
    bool compare_result_right = false;
    while (tmp != nullptr) {
      if constexpr (std::is_same_v<BaseElement, BaseLeft>) {
        compare_result_left = _left_compare(key, as_node(static_cast<CoreNode*>(tmp))->_left_element);
        compare_result_right = _left_compare(as_node(static_cast<CoreNode*>(tmp))->_left_element, key);
      } else {
        compare_result_left = _right_compare(key, as_node(tmp)->_right_element);
        compare_result_right = _right_compare(as_node(tmp)->_right_element, key);
      }

      if (compare_result_left) {
        res = {tmp, detail::InsertPlace::LEFT};
        tmp = tmp->_left;
      } else if (compare_result_right) {
        res = {tmp, detail::InsertPlace::RIGHT};
        tmp = tmp->_right;
      }
    }
    return res;
  }

  template <typename L, typename R>
  LeftIterator insert_impl(L&& left, R&& right) {
    if (find_left(left) != end_left() || find_right(right) != end_right()) {
      return end_left();
    }
    std::pair<BaseLeft*, detail::InsertPlace> tmpL = find_place<BaseLeft, Left>(left);
    std::pair<BaseRight*, detail::InsertPlace> tmpR = find_place<BaseRight, Right>(right);

    auto* new_element = new MapNode(std::forward<L>(left), std::forward<R>(right));

    ++_size;

    link_pair(tmpL.first, as_left(new_element), tmpL.second);
    link_pair(tmpR.first, as_right(new_element), tmpR.second);

    return LeftIterator(as_left(static_cast<CoreNode*>(new_element)));
  }

  template <typename U, typename Tag>
  Iterator<U, Tag> end() const noexcept {
    return Iterator<U, Tag>{static_cast<detail::BaseNode<Tag>*>(&_root)};
  }

  template <typename U, typename Tag>
  Iterator<U, Tag> begin(detail::BaseNode<Tag>* node) const noexcept {
    if (node == nullptr) {
      return end<U, Tag>();
    }
    while (node->_left != nullptr) {
      node = node->_left;
    }
    return Iterator<U, Tag>{node};
  }

  template <typename BaseElement>
  void link_pair(BaseElement* parent, BaseElement* child, detail::InsertPlace state) noexcept {
    if (child != nullptr) {
      child->_parent = parent;
    }
    if (parent != nullptr) {
      state == detail::InsertPlace::LEFT ? parent->_left = child : parent->_right = child;
    }
  }

  template <typename Tag, typename U>
  MapNode* get_default_node(const U& key) {
    if constexpr (std::is_same_v<Tag, detail::LeftTag>) {
      return new MapNode(key, Right());
    } else {
      return new MapNode(Left(), key);
    }
  }

  template <typename Tag>
  auto& get_element(MapNode* node) {
    if constexpr (std::is_same_v<Tag, detail::LeftTag>) {
      return node->_right_element;
    } else {
      return node->_left_element;
    }
  }

  template <typename U, typename Tag>
  const detail::reverse_type<U, Left, Right>& at_or_default(const U& key) {
    Iterator<U, Tag> it = find<U, Tag>(key);
    if (it != end<U, Tag>()) {
      return *(it.flip());
    }

    Iterator<detail::reverse_type<U, Left, Right>, detail::reverse_tag<Tag>> it_default =
        find<detail::reverse_type<U, Left, Right>, detail::reverse_tag<Tag>>(detail::reverse_type<U, Left, Right>());

    if (it_default != end<detail::reverse_type<U, Left, Right>, detail::reverse_tag<Tag>>()) {
      std::pair<detail::BaseNode<Tag>*, detail::InsertPlace> place = find_place<detail::BaseNode<Tag>, U>(key);

      MapNode* new_element = get_default_node<Tag>(key);

      link_pair(place.first, static_cast<detail::BaseNode<Tag>*>(new_element), place.second);

      link_pair(
          static_cast<detail::BaseNode<detail::reverse_tag<Tag>>*>(new_element),
          it_default._el->_left,
          detail::InsertPlace::LEFT
      );
      link_pair(
          static_cast<detail::BaseNode<detail::reverse_tag<Tag>>*>(new_element),
          it_default._el->_right,
          detail::InsertPlace::RIGHT
      );
      link_pair(
          it_default._el->_parent,
          static_cast<detail::BaseNode<detail::reverse_tag<Tag>>*>(new_element),
          it_default._el->_parent->_left == it_default._el ? detail::InsertPlace::LEFT : detail::InsertPlace::RIGHT
      );

      unlink_element(it_default.flip()._el);

      delete as_node(it_default._el);

      return get_element<Tag>(new_element);
    } else {
      if constexpr (std::is_same_v<Tag, detail::LeftTag>) {
        return *(insert(key, Right()).flip());
      } else {
        return *(insert(Left(), key));
      }
    }
  }

  template <typename U, typename Tag, bool Lower>
  Iterator<U, Tag> bound(const U& key) const {
    detail::BaseNode<Tag>* res = static_cast<detail::BaseNode<Tag>*>(&_root);
    detail::BaseNode<Tag>* tmp = static_cast<detail::BaseNode<Tag>*>(&_root)->_left;

    while (tmp != nullptr) {
      bool compare_result;
      if constexpr (Lower) {
        compare_result = !get_comparator<Tag, detail::compare_type<Tag, CompareLeft, CompareRight>>()(
            get_element<U, Tag>(as_node(tmp)),
            key
        );
      } else {
        compare_result = get_comparator<Tag, detail::compare_type<Tag, CompareLeft, CompareRight>>()(
            key,
            get_element<U, Tag>(as_node(tmp))
        );
      }
      if (compare_result) {
        res = tmp;
        tmp = tmp->_left;
      } else {
        tmp = tmp->_right;
      }
    }
    return Iterator<U, Tag>(res);
  }

  template <typename U, typename Tag>
  const U& get_element(MapNode* node) const noexcept {
    if constexpr (std::is_same_v<Tag, detail::LeftTag>) {
      return node->_left_element;
    } else {
      return node->_right_element;
    }
  }

  template <typename Tag, typename CompareType>
  constexpr CompareType& get_comparator() const noexcept {
    if constexpr (std::is_same_v<Tag, detail::LeftTag>) {
      return _left_compare;
    } else {
      return _right_compare;
    }
  }

  template <typename U>
  static constexpr BaseLeft* as_left(U* pointer) noexcept {
    return static_cast<BaseLeft*>(pointer);
  }

  template <typename U>
  static constexpr BaseRight* as_right(U* pointer) noexcept {
    return static_cast<BaseRight*>(pointer);
  }

  template <typename U>
  static constexpr MapNode* as_node(U* pointer) noexcept {
    return static_cast<MapNode*>(pointer);
  }

  mutable CoreNode _root;
  std::size_t _size = 0;
  [[no_unique_address]] mutable CompareLeft _left_compare;
  [[no_unique_address]] mutable CompareRight _right_compare;
};

} // namespace ct
