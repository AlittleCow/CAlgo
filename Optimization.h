#pragma once
#ifndef OPTIMIZATION_H
#define OPTIMIZATION_H

#include"DataFrameType.h"
#include<vector>

//目标函数、约束回调、nlopt 求解器封装

std::vector<double> solve_max_div(const DivOptData& data,const std::vector<double>& prev_weight);

std::vector<double> solve_mvo(const MvoOptData& data,const std::vector<double>& prev_weight);



#endif 
