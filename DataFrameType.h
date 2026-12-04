#pragma once
#ifndef DATAFRAME_TYPE_H
#define DATAFRAME_TYPE_H

#include <DataFrame/DataFrame.h>
#include <vector>

// 索引类型为字符串的 DataFrame
using DataFrame = hmdf::StdDataFrame<std::string>;
using Matrix = hmdf::Matrix<double>;

// 
struct DivOptData {
    Matrix stdev; 
    Matrix cov;   
    DivOptData(Matrix& s, Matrix& c) {
        stdev = s;
        cov = c;
    }
};

struct MvoOptData {
    Matrix cov;
    Matrix ret;
    int risk_averse;
    MvoOptData(Matrix& c, Matrix& r, int& ra) {
        cov = c;
        ret = r;
        risk_averse = ra;
    }
};




constexpr int None = -99999;

#endif 