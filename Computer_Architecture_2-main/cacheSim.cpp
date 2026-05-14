/* 046267 Computer Architecture - HW #2 */
/* Cache Simulator - Part 1: Includes, Constants, Block */

#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <cmath>
#include <cstdlib>

#define READ_OP  'r'
#define WRITE_OP 'w'

using std::vector;
using std::string;
using std::ifstream;
using std::stringstream;
using std::cerr;
using std::endl;
using std::cout;

/**
 * Represents a single block in cache. Contains valid and dirty bits.
 */
class Block {
public:
    bool valid;
    bool dirty;

    Block() : valid(false), dirty(false) {}
};

/**
 * A Way represents one entry in a set. Holds a tag, LRU counter, and a single block.
 */
class Way {
    public:
        unsigned tag;
        unsigned lru_counter;
        Block block;
    
        Way() : tag(0), lru_counter(0), block() {}
    };
    
    /**
     * A Set contains multiple ways, depending on the associativity level.
     */
    class Set {
    public:
        vector<Way> ways;
    
        Set(unsigned num_ways) {
            ways.resize(num_ways);
        }
    };

    /**
 * Cache class simulates a single cache level (L1 or L2) with LRU and Write-Back.
 */

class Cache {
    public:
        unsigned block_size_bytes;
        unsigned num_sets;
        unsigned num_ways;
        unsigned access_cycles;
        bool write_allocate;   // Determines write-allocate or write-no-allocate policy
        
    
        unsigned offset_bits;
        unsigned index_bits;
        unsigned tag_bits;
    
        vector<Set> sets; // Vector of sets, each containing multiple ways
    
        int hit_count;
        int miss_count;
    
        Cache(unsigned block_size_log2,
              unsigned cache_size_log2,
              unsigned assoc_log2,
              unsigned cycles,
              bool write_alloc)
            : access_cycles(cycles),
              write_allocate(write_alloc),
              hit_count(0),
              miss_count(0)
        {
            block_size_bytes = 1u << block_size_log2;
            num_ways = 1u << assoc_log2;
            num_sets = 1u << (cache_size_log2 - assoc_log2 - block_size_log2);
    
            offset_bits = block_size_log2;
            index_bits = cache_size_log2 - assoc_log2 - block_size_log2;
            tag_bits = 32 - offset_bits - index_bits;
    
            sets.reserve(num_sets);
            for (unsigned i = 0; i < num_sets; ++i) {
                sets.emplace_back(num_ways);
            }
        }
    
        /**
         * Parses a 32-bit address into tag, set index, and offset.
         */
        void parse_address(unsigned long address, unsigned &tag, unsigned &index, unsigned &offset) const {
            offset = address & ((1u << offset_bits) - 1); // Extract lower bits for offset
            index = (address >> offset_bits) & ((1u << index_bits) - 1); // Extract bits for index
            tag = address >> (offset_bits + index_bits); // Remaining bits are the tag
        }

            /**
     * Returns index of the block with matching tag and valid bit, or -1 if not found.
     */
    int find_block(unsigned tag, unsigned index) const {
        const Set &set = sets[index];
        for (unsigned i = 0; i < num_ways; ++i) {
            if (set.ways[i].block.valid && set.ways[i].tag == tag) {
                return i;
            }
        }
        return -1;
    }

    /**
     * Updates LRU counters: accessed way becomes most recent, others shift down.
     */
    
    void update_lru(unsigned index, int accessed_way) {
        unsigned prev = sets[index].ways[accessed_way].lru_counter;
        for (unsigned i = 0; i < num_ways; ++i) {
            if (i == (unsigned)accessed_way) {
                sets[index].ways[i].lru_counter = num_ways - 1;
            } else if (sets[index].ways[i].lru_counter > prev) {
                sets[index].ways[i].lru_counter--;
            }
        }
    }

    /**
     * Returns index of the LRU way (least recently used) in the given set.
     */
    int get_lru_way(unsigned index) const {
        for (unsigned i = 0; i < num_ways; ++i) {
            if (sets[index].ways[i].lru_counter == 0) {
                return i;
            }
        }
        return 0; // fallback
    }

    /**
     * Checks if a block is in the cache. If found, marks as hit and updates LRU.
     */
    bool access(unsigned long address, bool is_write) {
        unsigned tag, index, offset;
        parse_address(address, tag, index, offset);

        int way_index = find_block(tag, index);
        if (way_index >= 0) {
            hit_count++;
            if (is_write) {
                sets[index].ways[way_index].block.dirty = true;
            }
            update_lru(index, way_index);
            return true;
        }

        miss_count++;
        return false;
    }

    /**
     * Inserts a block into the cache. Evicts the LRU block and returns info about it.
     */
    void insert(unsigned long address, bool is_write,
                unsigned long &evicted_addr, bool &evicted_dirty, bool &evicted_valid) {

        //std::cout << "[L2 INSERT] addr = 0x" << std::hex << address << std::dec;
        // std::cout << (is_write ? " WRITE" : " READ") << "\n";            
        unsigned tag, index, offset;
        parse_address(address, tag, index, offset);

        int lru_way = get_lru_way(index);
        Way &victim = sets[index].ways[lru_way];

        // Report eviction info
        evicted_valid = victim.block.valid;
        evicted_dirty = victim.block.dirty;
        evicted_addr = (static_cast<unsigned long>(victim.tag) << (index_bits + offset_bits)) |
                       (static_cast<unsigned long>(index) << offset_bits);

        // Overwrite block
        victim.tag = tag;
        victim.block.valid = true;
        victim.block.dirty = is_write;
        update_lru(index, lru_way);
    }

    /**
     * Invalidates a block given its full address.
     */
    void invalidate(unsigned long address) {
        unsigned tag, index, offset;
        parse_address(address, tag, index, offset);
        int way_index = find_block(tag, index);
        if (way_index >= 0) {
            sets[index].ways[way_index].block.valid = false;
            sets[index].ways[way_index].lru_counter = 0;
        }
    }

    /**
     * Calculates miss rate of the cache.
     */
    double miss_rate() const {
        int total = hit_count + miss_count;
        return total == 0 ? 0.0 : (double)miss_count / total;
    }


/**
 * Reconstructs a memory address from tag and index.
 */
unsigned long address_from_fields(unsigned tag, unsigned index) const {
    return (static_cast<unsigned long>(tag) << (index_bits + offset_bits)) |
           (static_cast<unsigned long>(index) << offset_bits);
}

/**
 * Extracts the index (set number) from a full memory address.
 */
unsigned index_from_address(unsigned long address) const {
    return (address >> offset_bits) & ((1u << index_bits) - 1);
}

};

/**
 * CacheSim handles a 2-level inclusive cache with write-back and configurable allocation policy.
 */
class CacheSim {
    public:
        Cache L1;
        Cache L2;
        unsigned mem_cycles;
        unsigned memory_accesses;
    
        CacheSim(unsigned mem_cycles,
                 unsigned block_size_log2,
                 unsigned l1_size_log2, unsigned l1_assoc_log2, unsigned l1_cycles,
                 unsigned l2_size_log2, unsigned l2_assoc_log2, unsigned l2_cycles,
                 bool write_alloc)
            : L1(block_size_log2, l1_size_log2, l1_assoc_log2, l1_cycles, write_alloc),
              L2(block_size_log2, l2_size_log2, l2_assoc_log2, l2_cycles, write_alloc),
              mem_cycles(mem_cycles),
              memory_accesses(0)
        {}
    // end of CacheSim constructor


        /**
         * Process a memory access (read or write) from the trace.
         */


         void process(char op, unsigned long address) {
            bool is_write = (op == WRITE_OP);
            bool l2_hit = false;
            
            // Step 1: Try L1
            if (L1.access(address, is_write)) {
                return;
            }
            
            // Step 2: Handle No Write Allocate case for L1 miss
            if (is_write && !L1.write_allocate) {
                // Check L2 for hit/miss
                unsigned tag, index, offset;
                L2.parse_address(address, tag, index, offset);
                int way_index = L2.find_block(tag, index);
                l2_hit = (way_index >= 0);
                
                if (l2_hit) {
                    // L2 hit → mark dirty, update LRU, count as L2 hit
                    L2.hit_count++;
                    L2.sets[index].ways[way_index].block.dirty = true;
                    L2.update_lru(index, way_index);
                } else {
                    // L2 miss → count miss and memory access, don't cache
                    L2.miss_count++;
                    memory_accesses++;
                }
                return;
            }
            
            // Step 3: L2 Access for read or write-allocate case
            unsigned tag, index, offset;
            L2.parse_address(address, tag, index, offset);
            int way_index = L2.find_block(tag, index);
            l2_hit = (way_index >= 0);
            
            if (l2_hit) {
                L2.hit_count++;
                L2.update_lru(index, way_index);
                
                // If it's a write, mark L2 block as dirty
                if (is_write) {
                    L2.sets[index].ways[way_index].block.dirty = true;
                }
            } else {
                // L2 miss
                L2.miss_count++;
                memory_accesses++;
                
                // Step 4: Handle L2 miss - evict victim and insert new block
                int victim_way = L2.get_lru_way(index);
                Way &victim = L2.sets[index].ways[victim_way];
                
                // Inclusive eviction from L1 if victim is valid
                if (victim.block.valid) {
                    unsigned long evicted_addr = (static_cast<unsigned long>(victim.tag) << (L2.index_bits + L2.offset_bits)) |
                                                 (static_cast<unsigned long>(index) << L2.offset_bits);
                    
                    unsigned ev_tag, ev_index, ev_offset;
                    L1.parse_address(evicted_addr, ev_tag, ev_index, ev_offset);
                    int l1_way = L1.find_block(ev_tag, ev_index);
                    if (l1_way >= 0) {
                        L1.invalidate(evicted_addr);
                    }
                }
                
                // Insert new block into L2
                unsigned long dummy_addr;
                bool dummy_dirty, dummy_valid;
                L2.insert(address, is_write, dummy_addr, dummy_dirty, dummy_valid);
            }
            
            // Step 5: Insert into L1 (for read or write with write-allocate)
            unsigned long l1_evict_addr;
            bool l1_evict_dirty, l1_evict_valid;
            L1.insert(address, is_write, l1_evict_addr, l1_evict_dirty, l1_evict_valid);
            
            // Step 6: Handle L1 eviction writeback to L2
            if (l1_evict_valid && l1_evict_dirty) {
                // Parse evicted address for L2
                unsigned wb_tag, wb_index, wb_offset;
                L2.parse_address(l1_evict_addr, wb_tag, wb_index, wb_offset);
                
                // Check if block already exists in L2
                int existing_way = L2.find_block(wb_tag, wb_index);
                
                if (existing_way >= 0) {
                    // Block exists in L2 - just mark as dirty and update LRU
                    L2.sets[wb_index].ways[existing_way].block.dirty = true;
                    L2.update_lru(wb_index, existing_way);
                } else {
                    // Block doesn't exist in L2 - need to insert it
                    int victim_way = L2.get_lru_way(wb_index);
                    Way &victim = L2.sets[wb_index].ways[victim_way];
                    
                    // Handle inclusive eviction if victim is valid
                    if (victim.block.valid) {
                        unsigned long evicted_addr = (static_cast<unsigned long>(victim.tag) << (L2.index_bits + L2.offset_bits)) |
                                                     (static_cast<unsigned long>(wb_index) << L2.offset_bits);
                        
                        unsigned ev_tag, ev_index, ev_offset;
                        L1.parse_address(evicted_addr, ev_tag, ev_index, ev_offset);
                        int l1_way = L1.find_block(ev_tag, ev_index);
                        if (l1_way >= 0) {
                            L1.invalidate(evicted_addr);
                        }
                    }
                    
                    // Insert the writeback block into L2
                    unsigned long dummy_addr;
                    bool dummy_dirty, dummy_valid;
                    L2.insert(l1_evict_addr, true, dummy_addr, dummy_dirty, dummy_valid);
                }
            }
        }

        /// end of process function
        /**
         * Returns the L1 and L2 miss rates.
         */
    
        double get_l1_miss_rate() const {
            return L1.miss_rate();
        }
    
        double get_l2_miss_rate() const {
            return L2.miss_rate();
        }
    
        double get_avg_access_time() const {
            double total = L1.hit_count + L1.miss_count;
            double cycles =
                L1.hit_count * L1.access_cycles +
                L2.hit_count * (L1.access_cycles + L2.access_cycles) +
                memory_accesses * (L1.access_cycles + L2.access_cycles + mem_cycles);
                
    
            return total == 0 ? 0.0 : cycles / total;
        }
    };
    


    int main(int argc, char **argv) {
        if (argc < 19) {
            cerr << "Not enough arguments" << endl;
            return 0;
        }
    
        // Parse arguments
        char* trace_filename = argv[1];
        unsigned MemCyc = 0, BSize = 0, L1Size = 0, L2Size = 0;
        unsigned L1Assoc = 0, L2Assoc = 0, L1Cyc = 0, L2Cyc = 0, WrAlloc = 0;
    
        for (int i = 2; i < 19; i += 2) {
            string arg(argv[i]);
            if (arg == "--mem-cyc") {
                MemCyc = atoi(argv[i + 1]);
            } else if (arg == "--bsize") {
                BSize = atoi(argv[i + 1]);
            } else if (arg == "--l1-size") {
                L1Size = atoi(argv[i + 1]);
            } else if (arg == "--l2-size") {
                L2Size = atoi(argv[i + 1]);
            } else if (arg == "--l1-cyc") {
                L1Cyc = atoi(argv[i + 1]);
            } else if (arg == "--l2-cyc") {
                L2Cyc = atoi(argv[i + 1]);
            } else if (arg == "--l1-assoc") {
                L1Assoc = atoi(argv[i + 1]);
            } else if (arg == "--l2-assoc") {
                L2Assoc = atoi(argv[i + 1]);
            } else if (arg == "--wr-alloc") {
                WrAlloc = atoi(argv[i + 1]);
            } else {
                cerr << "Error in arguments" << endl;
                return 0;
            }
        }
    
        // Open trace file
        ifstream file(trace_filename);
        if (!file.is_open()) {
            cerr << "File not found" << endl;
            return 0;
        }
    
        // Initialize simulator
        CacheSim sim(MemCyc, BSize, L1Size, L1Assoc, L1Cyc, L2Size, L2Assoc, L2Cyc, WrAlloc);
    
        // Process trace
        string line;
        while (getline(file, line)) {
            stringstream ss(line);
            char operation;
            string address;
    
            if (!(ss >> operation >> address)) {
                cerr << "Command Format error" << endl;
                return 0;
            }
    
            if (address.substr(0, 2) != "0x") {
                cerr << "Invalid address format" << endl;
                return 0;
            }
    
            string hex_address = address.substr(2);
            unsigned long addr = strtoul(hex_address.c_str(), nullptr, 16);
    
            sim.process(operation, addr);
        }
    
        // Output results
        printf("L1miss=%.03f ", sim.get_l1_miss_rate());
        printf("L2miss=%.03f ", sim.get_l2_miss_rate());
        printf("AccTimeAvg=%.03f\n", sim.get_avg_access_time());
    
        return 0;
    }
    
