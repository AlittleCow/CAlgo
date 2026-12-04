#include"Optimization.h"
#include<nlopt.hpp>
#include<cmath>
#include"Utils.h"


/*------------约束函数-------------*/

//inequality    func_value<=0 
//equality      func_value==0

double sum_one(const std::vector<double>& w, std::vector<double>& grad, void* ) {
    //权重之和为1
    
    double sum = 0;
    for (int i = 0; i < w.size(); i++) {
        sum += w[i];
    }
    if(!grad.empty()){
        for (int i = 0; i < w.size(); i++) {
            grad[i] = 1;
        }
    }
    return sum - 1;
}

double turnover(const std::vector<double>& w,std::vector<double>& grad, void* pre_w) {
    // sum(|w - prev|) - 0.1
    std::vector<double> p_w = *static_cast<std::vector<double>*>(pre_w);
    double sum = 0;
    for (int i = 0; i < w.size(); i++) {
        sum += std::abs(w[i] - p_w[i]);
    }
    if (!grad.empty()) {
        for (int i = 0; i < w.size(); ++i) {
            const double d = w[i] - p_w[i];
            grad[i] = (d > 0.0) ? 1.0 : (d < 0.0 ? -1.0 : 0.0);
        }
    }

    return sum - 0.1;

}

double group0123_low(const std::vector<double>& w,std::vector<double>& grad,void*) {double s = w[0] + w[1] + w[2] + w[3];

    if (!grad.empty()) {
        std::fill(grad.begin(), grad.end(), 0.0);
        grad[0] = -1.0;
        grad[1] = -1.0;
        grad[2] = -1.0;
        grad[3] = -1.0;
    }

    return 0.15 - s;
}

double group0123_high(const std::vector<double>& w,std::vector<double>& grad,void*) {
    double s = w[0] + w[1] + w[2] + w[3];

    if (!grad.empty()) {
        std::fill(grad.begin(), grad.end(), 0.0);
        grad[0] = 1.0;
        grad[1] = 1.0;
        grad[2] = 1.0;
        grad[3] = 1.0;
    }

    return s - 0.35;
}

double group67_low(const std::vector<double>& w,std::vector<double>& grad,void*) {double s = w[6] + w[7];

    if (!grad.empty()) {
        std::fill(grad.begin(), grad.end(), 0.0);
        grad[6] = -1.0;
        grad[7] = -1.0;
    }

    return 0.15 - s;
}

double group67_high(const std::vector<double>& w,std::vector<double>& grad,void*){

    double s = w[6] + w[7];

    if (!grad.empty()) {
        std::fill(grad.begin(), grad.end(), 0.0);
        grad[6] = 1.0;
        grad[7] = 1.0;
    }

    return s - 0.35;
}

void set_constraints(nlopt::opt& opt, std::vector<double>* pre_v , int num) {

 
    void* p_v = static_cast<void*>(pre_v);

    std::vector<double> low_bound(num, 0.0);
    std::vector<double> up_bound(num, 1.0);

    // w4, w5 ∈ [0.15, 0.35]
    low_bound[4] = 0.15;
    low_bound[5] = 0.15;
    up_bound[4] = 0.35;
    up_bound[5] = 0.35;

    const double tol = 1e-8;

    opt.set_lower_bounds(low_bound); //不能做空
    opt.set_upper_bounds(up_bound);
    opt.add_equality_constraint(sum_one,nullptr); //权重合为一
    opt.add_inequality_constraint(turnover, p_v); //换手限制
    opt.add_inequality_constraint(group0123_low, nullptr);
    opt.add_inequality_constraint(group0123_high, nullptr, tol);
    opt.add_inequality_constraint(group67_low, nullptr, tol);
    opt.add_inequality_constraint(group67_high, nullptr, tol);
}




/*------------目标函数-------------*/


double div_objective(const std::vector<double>& w,std::vector<double>& grad, void* ctx) {
    // dot(w, stdev) / sqrt(quad_form(w, cov))
    const auto& d = *static_cast<const DivOptData*>(ctx);
    Matrix w_m = vector_to_matrix(w);
    double linear = (w_m.transpose() * d.stdev)(0,0);
    Matrix Cw = d.cov * w_m;
    double quad =(w_m.transpose() * Cw)(0, 0);

    if (quad <= 0.0) {
        if (!grad.empty()) {
            std::fill(grad.begin(), grad.end(), 0.0);
        }
        return 1e300;
    }

    double denom = std::sqrt(quad);

    if (!grad.empty()) {
        for (int i = 0; i < grad.size(); ++i) {
            grad[i] =
                -d.stdev(i, 0) / denom +
                linear * Cw(i, 0) / (quad * denom);
        }
    }

    return -(linear / denom);
}


double mvo_objective(const std::vector<double>& w,std::vector<double>& grad, void* ctx) {
    // -w'r + 0.5 * risk_averse * w'cov w
    const auto& d = *static_cast<const MvoOptData*>(ctx);

    Matrix w_m = vector_to_matrix(w);
    Matrix Cw = d.cov * w_m;

    double rt_dot = (w_m.transpose() * d.ret)(0, 0);
    double quad = (w_m.transpose() * Cw)(0, 0);

    if (!grad.empty()) {
        for (std::size_t i = 0; i < grad.size(); ++i) {
            grad[i] = -d.ret(i, 0) + d.risk_averse * Cw(i, 0);
        }
    }

    return -rt_dot + 0.5 * d.risk_averse * quad;
    
}


/*------------求解封装-------------*/


std::vector<double> solve_max_div(const DivOptData& data, const std::vector<double>& prev_weight) {
    const int n = static_cast<int>(prev_weight.size());

    nlopt::opt opt(nlopt::LD_SLSQP, n);
    opt.set_min_objective(div_objective, const_cast<DivOptData*>(&data));

    set_constraints(opt, const_cast<std::vector<double>*>(&prev_weight), n);


    opt.set_ftol_rel(1e-6); //对齐python
    opt.set_xtol_rel(1e-8); //防止x 容差过紧
    opt.set_maxeval(1000);

    std::vector<double> x = prev_weight;
    double val = 0.0;
    try {
        opt.optimize(x, val);
    }
    catch (const nlopt::roundoff_limited&) {
        // 正常终止：接受当前解
    }

    return x;
}

std::vector<double> solve_mvo(const MvoOptData& data, const std::vector<double>& prev_weight) {
    const int n = static_cast<int>(prev_weight.size());

    nlopt::opt opt(nlopt::LD_SLSQP, n);
    opt.set_min_objective(mvo_objective, const_cast<MvoOptData*>(&data));

    set_constraints(opt, const_cast<std::vector<double>*>(&prev_weight), n);


    opt.set_ftol_rel(1e-6);
    opt.set_xtol_rel(1e-8);
    opt.set_maxeval(1000);

    std::vector<double> x = prev_weight;
    double val = 0.0;

    try {
        opt.optimize(x, val);
    }
    catch (const nlopt::roundoff_limited&) {
        // 正常终止：接受当前解
    }
 
    return x;
}