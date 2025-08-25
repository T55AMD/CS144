#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include <memory>

class Reader;
class Writer;

class ByteStream
{
public:
  explicit ByteStream( uint64_t capacity );
  ~ByteStream() = default;
  
  // ✅ 实现拷贝语义和移动语义
  ByteStream(const ByteStream& other);
  ByteStream& operator=(const ByteStream& other);
  ByteStream(ByteStream&&) = default;
  ByteStream& operator=(ByteStream&&) = default;

  // Helper functions (provided) to access the ByteStream's Reader and Writer interfaces
  Reader& reader();
  const Reader& reader() const;
  Writer& writer();
  const Writer& writer() const;

  void set_error() { error_ = true; };       // Signal that the stream suffered an error.
  bool has_error() const { return error_; }; // Has the stream had an error?

protected:
  // ✅ RAII 风格的环形缓冲区
  class RingBuffer {
  private:
    std::vector<char> buffer_;     // RAII - vector 自动管理内存
    uint64_t capacity_;
    uint64_t head_{0};             // 读位置
    uint64_t tail_{0};             // 写位置  
    uint64_t size_{0};             // 当前数据量
    
  public:
    explicit RingBuffer(uint64_t capacity) 
        : buffer_(capacity), capacity_(capacity) {}
    
    // ✅ 拷贝构造函数
    RingBuffer(const RingBuffer& other)
        : buffer_(other.buffer_)
        , capacity_(other.capacity_)
        , head_(other.head_)
        , tail_(other.tail_)
        , size_(other.size_) {}
    
    // ✅ 拷贝赋值操作符
    RingBuffer& operator=(const RingBuffer& other) {
        if (this != &other) {
            buffer_ = other.buffer_;
            capacity_ = other.capacity_;
            head_ = other.head_;
            tail_ = other.tail_;
            size_ = other.size_;
        }
        return *this;
    }
    
    // 核心操作
    uint64_t available_space() const { return capacity_ - size_; }
    uint64_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    bool full() const { return size_ == capacity_; }
    
    // 写入数据
    uint64_t push(std::string_view data);
    
    // 读取数据 - 返回连续可读数据的视图
    std::string_view peek() const;
    std::string_view peek(uint64_t max_len) const;
    
    // 移除数据
    void pop(uint64_t len);
    
  private:
    uint64_t get_continuous_readable() const;
    uint64_t get_continuous_writable() const;
  };
  
  // ✅ 调整成员变量顺序，按声明顺序初始化
  std::unique_ptr<RingBuffer> ring_buffer_;
  uint64_t capacity_;
  uint64_t pushed_bytes_{0};
  uint64_t poped_bytes_{0};
  bool error_{false};
  bool closed_{false};
};

class Writer : public ByteStream
{
public:
  void push( std::string data ); // Push data to stream, but only as much as available capacity allows.
  void close();                  // Signal that the stream has reached its ending. Nothing more will be written.

  bool is_closed() const;              // Has the stream been closed?
  uint64_t available_capacity() const; // How many bytes can be pushed to the stream right now?
  uint64_t bytes_pushed() const;       // Total number of bytes cumulatively pushed to the stream
};

class Reader : public ByteStream
{
public:
  std::string_view peek() const; // Peek at the next bytes in the buffer
  void pop( uint64_t len );      // Remove `len` bytes from the buffer

  bool is_finished() const;        // Is the stream finished (closed and fully popped)?
  uint64_t bytes_buffered() const; // Number of bytes currently buffered (pushed and not popped)
  uint64_t bytes_popped() const;   // Total number of bytes cumulatively popped from stream
};

/*
 * read: A (provided) helper function thats peeks and pops up to `max_len` bytes
 * from a ByteStream Reader into a string;
 */
void read( Reader& reader, uint64_t max_len, std::string& out );
