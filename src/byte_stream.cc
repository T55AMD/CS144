#include "byte_stream.hh"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <cstring>
using namespace std;

// ===== RingBuffer 实现 =====

uint64_t
ByteStream::RingBuffer::push( string_view data ) {
  uint64_t available = available_space();
  uint64_t to_write = min( data.size(), available );

  if ( to_write == 0 )
    return 0;

  const char* src = data.data();
  uint64_t remaining = to_write;

  while ( remaining > 0 ) {
    // ✅ 计算到缓冲区末尾的连续空间
    uint64_t space_to_end = capacity_ - tail_;
    uint64_t chunk = min( remaining, space_to_end );

    // ✅ 批量拷贝
    std::memcpy( &buffer_[tail_], src, chunk );

    // ✅ 更新指针
    src += chunk;
    tail_ = ( tail_ + chunk ) % capacity_;
    remaining -= chunk;
  }

  size_ += to_write;
  return to_write;
}

string_view
ByteStream::RingBuffer::peek() const {
  if ( empty() ) {
    return {};
  }

  // ✅ 返回从 head 开始的连续数据
  uint64_t continuous = get_continuous_readable();
  return string_view( &buffer_[head_], continuous );
}

string_view
ByteStream::RingBuffer::peek( uint64_t max_len ) const {
  auto full_view = peek();
  if ( full_view.size() <= max_len ) {
    return full_view;
  }
  return full_view.substr( 0, max_len );
}

void
ByteStream::RingBuffer::pop( uint64_t len ) {
  uint64_t to_pop = min( len, size_ );
  head_ = ( head_ + to_pop ) % capacity_; // ✅ O(1) 操作！
  size_ -= to_pop;
}

uint64_t
ByteStream::RingBuffer::get_continuous_readable() const {
  if ( empty() )
    return 0;

  // 如果数据没有跨越缓冲区边界
  if ( head_ < tail_ ) {
    return tail_ - head_;
  }

  // 如果数据跨越了缓冲区边界，返回到末尾的连续数据
  return capacity_ - head_;
}

uint64_t
ByteStream::RingBuffer::get_continuous_writable() const {
  if ( full() )
    return 0;

  // 如果写指针在读指针前面
  if ( tail_ < head_ ) {
    return head_ - tail_;
  }

  // 如果写指针在读指针后面或相等，返回到末尾的空间
  return capacity_ - tail_;
}

// ===== ByteStream 实现 =====

ByteStream::ByteStream( uint64_t capacity )
  : ring_buffer_( make_unique<RingBuffer>( capacity ) ) // ✅ 按声明顺序初始化
  , capacity_( capacity ) {
  if ( capacity == 0 ) {
    throw invalid_argument( "ByteStream capacity must be positive" );
  }
}

// ✅ 拷贝构造函数
ByteStream::ByteStream( const ByteStream& other )
  : ring_buffer_( std::make_unique<RingBuffer>( *other.ring_buffer_ ) )
  , capacity_( other.capacity_ )
  , pushed_bytes_( other.pushed_bytes_ )
  , poped_bytes_( other.poped_bytes_ )
  , error_( other.error_ )
  , closed_( other.closed_ ) {}

// ✅ 拷贝赋值操作符
ByteStream&
ByteStream::operator=( const ByteStream& other ) {
  if ( this != &other ) {
    ring_buffer_ = std::make_unique<RingBuffer>( *other.ring_buffer_ );
    capacity_ = other.capacity_;
    pushed_bytes_ = other.pushed_bytes_;
    poped_bytes_ = other.poped_bytes_;
    error_ = other.error_;
    closed_ = other.closed_;
  }
  return *this;
}

Reader&
ByteStream::reader() {
  return static_cast<Reader&>( *this );
}

const Reader&
ByteStream::reader() const {
  return static_cast<const Reader&>( *this );
}

Writer&
ByteStream::writer() {
  return static_cast<Writer&>( *this );
}

const Writer&
ByteStream::writer() const {
  return static_cast<const Writer&>( *this );
}

// ===== Writer 实现 =====

void
Writer::push( string data ) {
  if ( has_error() || is_closed() ) {
    return;
  }

  uint64_t written = ring_buffer_->push( data ); // ✅ 批量写入
  pushed_bytes_ += written;
}

void
Writer::close() {
  closed_ = true;
}

bool
Writer::is_closed() const {
  return closed_;
}

uint64_t
Writer::available_capacity() const {
  return ring_buffer_->available_space();
}

uint64_t
Writer::bytes_pushed() const {
  return pushed_bytes_;
}

// ===== Reader 实现 =====

string_view
Reader::peek() const {
  return ring_buffer_->peek(); // ✅ 返回连续可读数据
}

void
Reader::pop( uint64_t len ) {
  uint64_t to_pop = min( len, ring_buffer_->size() );
  ring_buffer_->pop( to_pop ); // ✅ O(1) 操作
  poped_bytes_ += to_pop;
}

bool
Reader::is_finished() const {
  return closed_ && ring_buffer_->empty();
}

uint64_t
Reader::bytes_buffered() const {
  return ring_buffer_->size();
}

uint64_t
Reader::bytes_popped() const {
  return poped_bytes_;
}

// ===== 辅助函数 =====

void
read( Reader& reader, uint64_t max_len, string& out ) {
  auto view = reader.peek();
  uint64_t to_read = min( max_len, view.size() );

  out.assign( view.data(), to_read );
  reader.pop( to_read );
}
