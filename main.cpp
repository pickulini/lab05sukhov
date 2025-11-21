#include <memory_resource>
#include <vector>
#include <cstddef>
#include <memory>
#include <iostream>

class FixedBufferVectorResource : public std::pmr::memory_resource {
private:
    void* buffer;
    size_t buffer_size;
    size_t offset;
    std::vector<std::pair<void*, size_t>> allocations;

public:
    FixedBufferVectorResource(size_t size) : buffer_size(size), offset(0) {
        buffer = ::operator new(size);
    }

    ~FixedBufferVectorResource() {
        for (auto& alloc : allocations) {
            if (alloc.first) {
                ::operator delete(alloc.first);
            }
        }
        ::operator delete(buffer);
    }

protected:
    void* do_allocate(size_t bytes, size_t alignment) override {
        for (auto& alloc : allocations) {
            if (!alloc.first && alloc.second >= bytes) {
                alloc.first = ::operator new(bytes);
                alloc.second = bytes;
                return alloc.first;
            }
        }

        if (offset + bytes <= buffer_size) {
            void* ptr = static_cast<char*>(buffer) + offset;
            offset += bytes;
            allocations.emplace_back(ptr, bytes);
            return ptr;
        }

        throw std::bad_alloc();
    }

    void do_deallocate(void* p, size_t bytes, size_t alignment) override {
        for (auto& alloc : allocations) {
            if (alloc.first == p) {
                ::operator delete(alloc.first);
                alloc.first = nullptr;
                break;
            }
        }
    }

    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }
};

template<typename T>
class Queue {
private:
    struct Node {
        T data;
        Node* next;
        Node(const T& value) : data(value), next(nullptr) {}
    };

    Node* head;
    Node* tail;
    std::pmr::polymorphic_allocator<Node> alloc;

public:
    Queue(std::pmr::memory_resource* mr = std::pmr::get_default_resource()) 
        : head(nullptr), tail(nullptr), alloc(mr) {}

    ~Queue() {
        while (head) {
            pop();
        }
    }

    void push(const T& value) {
        Node* new_node = alloc.new_object<Node>(value);
        if (!tail) {
            head = tail = new_node;
        } else {
            tail->next = new_node;
            tail = new_node;
        }
    }

    void pop() {
        if (!head) return;
        Node* old_head = head;
        head = head->next;
        if (!head) tail = nullptr;
        alloc.delete_object(old_head);
    }

    T& front() { return head->data; }
    const T& front() const { return head->data; }
    bool empty() const { return head == nullptr; }

    class iterator {
    private:
        Node* current;
    public:
        iterator(Node* node = nullptr) : current(node) {}
        T& operator*() { return current->data; }
        iterator& operator++() { current = current->next; return *this; }
        iterator operator++(int) { iterator tmp = *this; ++(*this); return tmp; }
        bool operator==(const iterator& other) const { return current == other.current; }
        bool operator!=(const iterator& other) const { return current != other.current; }
    };

    iterator begin() { return iterator(head); }
    iterator end() { return iterator(nullptr); }
};

struct TestStruct {
    int a, b, c;
    TestStruct(int x, int y, int z) : a(x), b(y), c(z) {}
};

int main() {
    FixedBufferVectorResource resource(1024);
    
    Queue<int> int_queue(&resource);
    for (int i = 0; i < 5; ++i) {
        int_queue.push(i);
    }
    
    std::cout << "Integer queue: ";
    for (auto it = int_queue.begin(); it != int_queue.end(); ++it) {
        std::cout << *it << " ";
    }
    std::cout << "\n";
    
    Queue<TestStruct> struct_queue(&resource);
    for (int i = 0; i < 3; ++i) {
        struct_queue.push(TestStruct{i, i+1, i+2});
    }
    
    std::cout << "Struct queue: ";
    for (auto it = struct_queue.begin(); it != struct_queue.end(); ++it) {
        std::cout << "(" << it->a << "," << it->b << "," << it->c << ") ";
    }
    std::cout << "\n";

    return 0;
}
