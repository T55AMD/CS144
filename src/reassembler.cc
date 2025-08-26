#include "reassembler.hh"
#include "debug.hh"
#include <iomanip>
#include <iostream>

// 添加调试开关宏
#define REASSEMBLER_DEBUG 0 // 设置为 0 可关闭所有调试输出

#if REASSEMBLER_DEBUG
#define DEBUG_LOG( x ) std::cerr << x
#define DEBUG_LOGLN( x ) std::cerr << x << "\n"
#else
#define DEBUG_LOG( x )
#define DEBUG_LOGLN( x )
#endif

using namespace std;
Reassembler::MapIterator
Reassembler::merge( MapIterator it1, MapIterator it2 ) {

  auto print_data = []( const std::string& s ) {
    DEBUG_LOG( "'" );
    for ( size_t i = 0; i < s.size(); ++i ) {
      unsigned char c = s[i];
      if ( c >= 32 && c <= 126 ) {
        DEBUG_LOG( c );
      } else {
        DEBUG_LOG(
          "\\x" << std::hex << std::setfill( '0' ) << std::setw( 2 ) << (int)c
                << std::dec );
      }
    }
    DEBUG_LOG( "' (len=" << s.size() << ")" );
  };

  DEBUG_LOGLN( "=== MERGE START ===" );

  if ( it1 == this->reassembler.end() || it2 == this->reassembler.end() ) {
    DEBUG_LOGLN( "MERGE: One iterator is end(), aborting" );
    return this->reassembler.end();
  }

  DEBUG_LOG(
    "MERGE: it1=[" << it1->first << ", "
                   << ( it1->first + it1->second.size() - 1 ) << "] data=" );
  print_data( it1->second );
  DEBUG_LOGLN( "" );

  DEBUG_LOG(
    "MERGE: it2=[" << it2->first << ", "
                   << ( it2->first + it2->second.size() - 1 ) << "] data=" );
  print_data( it2->second );
  DEBUG_LOGLN( "" );

  // 确保 it1 在 it2 前面
  if ( it1->first > it2->first ) {
    DEBUG_LOGLN( "MERGE: Swapping it1 and it2" );
    std::swap( it1, it2 );
    DEBUG_LOG(
      "MERGE: After swap - it1=["
      << it1->first << ", " << ( it1->first + it1->second.size() - 1 )
      << "] it2=[" << it2->first << ", "
      << ( it2->first + it2->second.size() - 1 ) << "]" );
  }

  uint64_t start1 = it1->first;
  uint64_t end1 = start1 + it1->second.size() - 1;
  uint64_t start2 = it2->first;
  uint64_t end2 = start2 + it2->second.size() - 1;

  DEBUG_LOG(
    "MERGE: Calculated ranges - [" << start1 << "-" << end1 << "] and ["
                                   << start2 << "-" << end2 << "]" );
  // 检查是否可以合并
  if ( end1 + 1 < start2 ) {
    DEBUG_LOGLN(
      "MERGE: Cannot merge - gap between segments (end1+1="
      << ( end1 + 1 ) << " < start2=" << start2 << ")" );
    return this->reassembler.end();
  }

  DEBUG_LOGLN( "MERGE: Segments can be merged" );

  // 使用 move 避免拷贝
  std::string merged_data = std::move( it1->second );
  DEBUG_LOG( "MERGE: Started with data='" << merged_data << "'" );

  if ( start2 <= end1 ) {
    DEBUG_LOGLN(
      "MERGE: Overlap detected (start2=" << start2 << " <= end1=" << end1
                                         << ")" );
    // 有重叠
    if ( end2 > end1 ) {
      uint64_t new_data_start = end1 + 1;
      uint64_t substr_pos = new_data_start - start2;
      DEBUG_LOG(
        "MERGE: Need to append from position " << substr_pos
                                               << " of it2->second" );
      DEBUG_LOG(
        "MERGE: it2->second='" << it2->second
                               << "', substr_pos=" << substr_pos );

      if ( substr_pos < it2->second.length() ) {
        std::string append_part = it2->second.substr( substr_pos );
        DEBUG_LOG( "MERGE: Appending '" << append_part << "'" );
        merged_data += append_part;
      } else {
        DEBUG_LOGLN( "MERGE: substr_pos >= length, nothing to append" );
      }
    } else {
      DEBUG_LOGLN(
        "MERGE: it2 is completely contained in it1, no new data to add" );
    }
  } else {
    DEBUG_LOG(
      "MERGE: Adjacent segments, appending full it2->second='" << it2->second
                                                               << "'" );
    // 相邻，直接移动连接
    merged_data += std::move( it2->second );
  }

  DEBUG_LOG( "MERGE: Final merged_data='" << merged_data << "'" );

  uint64_t new_start = start1;
  DEBUG_LOG(
    "MERGE: New segment will be ["
    << new_start << "-" << ( new_start + merged_data.size() - 1 ) << "]" );

  // 删除原区间（注意：删除后 it1, it2 失效）
  DEBUG_LOGLN( "MERGE: Erasing original segments" );
  this->reassembler.erase( it1 );
  this->reassembler.erase( it2 );

  // 移动插入合并后的数据
  auto [result_it, inserted]
    = this->reassembler.emplace( new_start, std::move( merged_data ) );
  DEBUG_LOGLN( "MERGE: Inserted new segment, success=" << inserted );
  DEBUG_LOG(
    "MERGE: Result segment=["
    << result_it->first << "-"
    << ( result_it->first + result_it->second.size() - 1 ) << "] data='"
    << result_it->second << "'" );
  DEBUG_LOGLN( "=== MERGE END ===" );

  return result_it;
}
void
Reassembler::insert(
  uint64_t first_index,
  string data,
  bool is_last_substring ) {
  DEBUG_LOGLN( "INSERT START!" );
  DEBUG_LOGLN( "INIT STR:" << data );

  // 检查是不是最后一个包
  if ( is_last_substring ) {
    this->write_tail_ = first_index + data.length();
  }
  auto [valid, adjusted_index, adjusted_data]
    = apply_capacity_constraints( first_index, data );

  if ( !valid ) {
    return;
  }
  first_index = adjusted_index;
  data = std::move( adjusted_data );

  DEBUG_LOGLN( "DATA AFTER CHECKING:" << data );

  auto prev = this->reassembler.end(), curr = prev;
  merge_pre( first_index, data, prev, curr );
  DEBUG_LOGLN(
    "INSERT: L=" << curr->first << " LEN= " << curr->second.length() );

  // 步骤2：删除被当前节点覆盖的后续节点
  auto cur1 = curr;
  ++cur1;

  uint64_t curr_start = curr->first;
  uint64_t curr_end = curr_start + curr->second.length() - 1;

  while ( cur1 != this->reassembler.end()
          && cur1->first + cur1->second.length() - 1
               <= curr_end ) { // 如果后续节点被覆盖
    auto to_erase = cur1;
    DEBUG_LOGLN(
      "ERASE: L" << cur1->first << " LEN " << cur1->second.length() );

    ++cur1;
    this->reassembler.erase( to_erase ); // 删除被覆盖的节点
  }

  // 步骤3：与紧邻的后一个节点合并
  if ( cur1 != this->reassembler.end() ) {
    auto merged_result = merge( curr, cur1 );
    if ( merged_result != this->reassembler.end() ) {
      curr = merged_result;
    }
  }
  DEBUG_LOGLN(
    "INSERT(MERGED): L=" << curr->first << " LEN= " << curr->second.length() );
  DEBUG_LOGLN( "CURRENT STR: " << curr->second );
  if ( curr->first == this->write_head_ ) {
    DEBUG_LOGLN( "WRITE INTO BUFF: LEN=" << curr->second.length() );
    this->output_.writer().push( curr->second );
    this->write_head_ += curr->second.length();
    this->reassembler.erase( curr ); // 删除 curr 指向的元素
  }
  if (
    this->write_tail_ != INVALID_CAPACITY
    && this->write_head_ == this->write_tail_ ) {
    this->output_.writer().close();
  }
  DEBUG_LOGLN( "END OF INSERT!" );
}

// How many bytes are stored in the Reassembler itself?
// This function is for testing only; don't add extra state to support it.
uint64_t
Reassembler::count_bytes_pending() const {
  uint64_t size = 0;
  for ( auto it : this->reassembler ) {
    size += it.second.length();
    DEBUG_LOGLN(
      "PENDING: L " << it.first << " " << " LEN" << it.second.length() );
  }
  return size;
}
std::tuple<bool, uint64_t, std::string>
Reassembler::apply_capacity_constraints(
  uint64_t first_index,
  const std::string& data ) {
  std::string mutable_data = data; // 创建可修改的副本
  uint64_t mutable_index = first_index;

  if ( first_index < this->write_head_ ) {
    uint64_t skip_bytes = this->write_head_ - first_index;
    if ( skip_bytes >= data.length() ) {
      return { false, first_index, data }; // ✅ 返回完整的 tuple
    }
    mutable_data = data.substr( skip_bytes ); // ✅ 修改副本
    mutable_index = this->write_head_;
  }

  // 边界检查2：检查容量限制
  uint64_t available_capacity = this->output_.writer().available_capacity();
  if ( available_capacity == 0 ) {
    return { false, mutable_index, mutable_data }; // ✅ 返回 tuple
  }

  uint64_t max_acceptable_index = this->write_head_ + available_capacity - 1;

  if ( mutable_index > max_acceptable_index ) {
    return { false, mutable_index, mutable_data }; // ✅ 返回 tuple
  }

  // 如果数据部分超出容量，截断数据
  uint64_t data_end_index = mutable_index + mutable_data.length() - 1;
  if ( data_end_index > max_acceptable_index ) {
    uint64_t allowed_length = max_acceptable_index - mutable_index + 1;
    mutable_data = mutable_data.substr( 0, allowed_length );
  }

  return { true, mutable_index, mutable_data }; // ✅ 返回成功的 tuple
}

void
Reassembler::merge_pre(
  uint64_t first_index,
  const std::string& data,
  MapIterator& prev,
  MapIterator& curr ) {
  if ( this->reassembler.empty() ) {
    auto [curr_it, inserted]
      = this->reassembler.insert( make_pair( first_index, data ) );
    curr = curr_it;
    return;
  } // 特判为空
  if ( this->reassembler.find( first_index ) != this->reassembler.end() ) {
    auto [curr_it, inserted]
      = this->reassembler.insert( make_pair( first_index, data ) );
    curr = curr_it;
    if ( this->reassembler[first_index].length() < data.length() ) {
      DEBUG_LOGLN( "DATA1 " << data );
      this->reassembler[first_index] = move( data );
    }
    return;
  } // 特判提前存在
  auto it = this->reassembler.lower_bound( first_index );

  // 步骤1：与前一个节点合并

  if ( it != this->reassembler.begin() ) { //
    --it;                                  // 现在 it 指向前一个元素
    prev = it;
    auto [curr_it, inserted]
      = this->reassembler.insert( make_pair( first_index, data ) );
    curr = curr_it;
    auto merged_iter_ = merge( prev, curr );
    if ( merged_iter_ != this->reassembler.end() ) {
      curr = merged_iter_;
    }
  } else {
    auto [curr_it1, inserted1]
      = this->reassembler.insert( make_pair( first_index, data ) );
    curr = curr_it1;
  }
  return;
}