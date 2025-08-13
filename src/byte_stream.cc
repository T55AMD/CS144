#include "byte_stream.hh"

using namespace std;

ByteStream::ByteStream( uint64_t capacity ) : capacity_( capacity ),buffer{} {}

void Writer::push( string data )
{
  uint64_t len = min( data.length(), this->capacity_ - this->buffer.size() );
  for ( uint64_t i = 0; i < len; i++ ) {
    buffer.push( data[i] );
  }
  this->pushed_bytes_ += len;
}

void Writer::close()
{
  this->closed_ = true;
}

bool Writer::is_closed() const
{
  return this->closed_;
}

uint64_t Writer::available_capacity() const
{
  return this->capacity_ - this->buffer.size();
}

uint64_t Writer::bytes_pushed() const
{
  return this->pushed_bytes_;
}

string_view Reader::peek() const
{
  if ( this->buffer.empty() ) {
    return "";
  }
  return std::string_view(&buffer.front(), 1); // 第一段连续字节
}

void Reader::pop( uint64_t len )
{
  uint64_t len_=min(len,this->buffer.size());
  this->poped_bytes_+=len_;
  while(len_ --){
    this->buffer.pop();
  }
}

bool Reader::is_finished() const
{
  return { this->closed_ && this->buffer.empty() }; // Your code here.
}

uint64_t Reader::bytes_buffered() const
{
  return {this->buffer.size()}; // Your code here.
}

uint64_t Reader::bytes_popped() const
{
  return {this->poped_bytes_}; // Your code here.
}
