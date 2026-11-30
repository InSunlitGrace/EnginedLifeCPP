#pragma once
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>
#include "core/cells.hpp"
#include "core/directions.hpp"

namespace le{

inline constexpr uint32_t kNoOwner=0xFFFFFFFFu;

// zone multipliers are stored in hundredths, so 100 is neutral
inline constexpr uint16_t kNeutralZone=100;
inline constexpr uint16_t kMaxFertility=300;
inline constexpr uint16_t kMaxMutation=500;

// flat structure-of-arrays grid with a one-cell border of CellType::border.
// reading types is valid one step outside the grid, so rays and neighbour checks
// need no bounds test. anything further out needs inBounds first.
// either axis can wrap around, so that leaving one side arrives at the other. positions
// then go through locate (or near and beside) before they are used
class Grid{
public:
    Grid(int cols,int rows){resize(cols,rows);}

    // clears everything, including zones
    void resize(int cols,int rows);
    // clears cell types and owners. zones are kept
    void fill(CellType type,bool keep_walls=false);

    int cols() const{return cols_;}
    int rows() const{return rows_;}
    bool inBounds(int c,int r) const{
        return static_cast<unsigned>(c)<static_cast<unsigned>(cols_)&&
               static_cast<unsigned>(r)<static_cast<unsigned>(rows_);
    }
    Offset center() const{return {cols_/2,rows_/2};}

    // kept by resize and fill
    void setWrap(bool x,bool y){
        wrap_x_=x;
        wrap_y_=y;
    }
    bool wrapX() const{return wrap_x_;}
    bool wrapY() const{return wrap_y_;}
    bool wraps() const{return wrap_x_||wrap_y_;}
    // moves a position onto the grid along the wrapped axes. true if it is then inside
    bool locate(int& c,int& r) const{
        if(inBounds(c,r))
            return true; // the usual case, kept cheap
        if(wrap_x_)
            c=modulo(c,cols_);
        if(wrap_y_)
            r=modulo(r,rows_);
        return inBounds(c,r);
    }
    // the index of any position, or of a border square if it is outside
    size_t near(int c,int r) const{return locate(c,r)?index(c,r):index(-1,-1);}
    // the square at a one step offset from a square inside the grid, whose index is i
    size_t beside(size_t i,Offset at,Offset o) const{
        if(wraps()) [[unlikely]]
            return wrappedNear(at.c+o.c,at.r+o.r);
        return i+step(o);
    }
    // the first and last column (or row) within radius of middle, naming no square twice
    static std::pair<int,int> reach(int middle,int radius,int size,bool wrap){
        if(wrap&&radius>=size/2+size%2)
            return {middle-size/2,middle-size/2+size-1};
        return {middle-radius,middle+radius};
    }

    // valid for -1<=c<=cols and -1<=r<=rows
    size_t index(int c,int r) const{
        return static_cast<size_t>(r+1)*stride_+static_cast<size_t>(c+1);
    }
    // add to an index to move by this offset
    ptrdiff_t step(Offset o) const{return static_cast<ptrdiff_t>(o.r)*static_cast<ptrdiff_t>(stride_)+o.c;}
    size_t size() const{return type_.size();}

    CellType type(size_t i) const{return type_[i];}
    uint32_t owner(size_t i) const{return owner_[i];}
    uint16_t cellIndex(size_t i) const{return cell_idx_[i];}
    void set(size_t i,CellType type,uint32_t owner=kNoOwner,uint16_t cell_idx=0){
        type_[i]=type;
        owner_[i]=owner;
        cell_idx_[i]=cell_idx;
    }

    double fertility(size_t i) const{return fertility_[i]/100.0;}
    double mutation(size_t i) const{return mutation_[i]/100.0;}
    uint16_t fertilityRaw(size_t i) const{return fertility_[i];}
    uint16_t mutationRaw(size_t i) const{return mutation_[i];}
    void setFertilityRaw(size_t i,uint16_t value){fertility_[i]=value;}
    void setMutationRaw(size_t i,uint16_t value){mutation_[i]=value;}

    // for uploading to the GPU later. includes the border
    const CellType* types() const{return type_.data();}

    // matches the grid hash printed by tools/jsref
    uint32_t hash() const;

private:
    // out of line, so the code for a world without wrapping stays small
    [[gnu::noinline]] size_t wrappedNear(int c,int r) const{return near(c,r);}
    static int modulo(int value,int size){
        if(static_cast<unsigned>(value)<static_cast<unsigned>(size))
            return value;
        const int rest=value%size;
        return rest<0?rest+size:rest;
    }

    bool wrap_x_=false;
    bool wrap_y_=false;
    int cols_=0;
    int rows_=0;
    size_t stride_=0;
    std::vector<CellType> type_;
    std::vector<uint32_t> owner_;
    std::vector<uint16_t> cell_idx_;
    std::vector<uint16_t> fertility_;
    std::vector<uint16_t> mutation_;
};

}
