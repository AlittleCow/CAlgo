#include <chrono>


#include <iostream>
#include <map>  //字典
#include <string>
#include <numeric>
#include <limits>
#include <cmath>
#include <iomanip>
#include <vector>
#include <utility>


#include "DataFrameType.h"
#include "XlsReader.h"
#include "Utils.h"
#include "Optimization.h"

class EvaluatePNL {

private:
	std::vector<double> pnl;
	std::vector<std::string> dates;
	int yr_dates;
	int win, no_draw;
	std::vector<double> pnl_diff;
	struct DrawdownResult {
		double value{ 0.0 };
		int peak{ 0 };  // 高买日的下标
		int trough{ 0 }; // 低卖日的下标
	};
	DrawdownResult result;

	//均值
	double series_mean(const std::vector<double>& v) {
		return std::accumulate(v.begin(), v.end(), 0.0) / static_cast<double>(v.size());
	}

	//标准差
	double series_std_sample(const std::vector<double>& v) {
		double m = series_mean(v);
		double acc = 0.0;
		for (double x : v) { double d = x - m; acc += d * d; }
		return std::sqrt(acc / static_cast<double>(v.size() - 1));
	}

	void init() {

		win = 0;no_draw = 0;
		pnl_diff.clear();
		for (std::size_t i = 1; i < pnl.size(); ++i) {
			double d = pnl[i] - pnl[i - 1];
			if (d != 0.0) {
				no_draw++;
				if(d>0)
					win++;
				pnl_diff.push_back(d);
			}
		}
	}

	//将将日期字符串转换需要的格式YYYYMMDD
	std::string date_to_format(const std::string& s) {
		return s.substr(0, 4) + s.substr(5, 2) + s.substr(8, 2);
	}



	double get_return() {
		return series_mean(pnl_diff)*yr_dates;
	}

	double get_std(){
		return series_std_sample(pnl_diff) * (std::sqrt(yr_dates));
	}

	double get_sharp(){
		return get_return() / get_std();
	}

	void get_max_drawdown() {
		/*
		double best = pnl[0] - pnl[1];
		int best_left = 0;
		int best_right = 1;

		for (int i = 0; i + 1 < pnl.size(); ++i) {
			for (int j = i + 1; j < pnl.size(); ++j) {
				double d = pnl[i] - pnl[j];

				if (d > best) {
					best = d;
					best_left = i;
					best_right = j;
				}
			}
		}

		result.value = best;
		result.peak = best_left;
		result.trough = best_right;*/    

		double peak_value = pnl[0];   // 截至当前位置的历史最高值
		int peak_record = 0;   // 当前位置历史最高值的位置

		double value = 0;      // 目前记录的最大回撤值
		int peak = 0;          // 目前记录的最大回撤值的买入位置
		int trough = 0;        // 卖出位置
		for (int i = 1; i  < pnl.size(); i++)
		{
			if (peak_value - pnl[i] > value)
			{
				value = peak_value - pnl[i];
                peak = peak_record;
                trough = i;
			}
			if (pnl[i] > peak_value)
			{
				peak_value = pnl[i];
                peak_record = i;
			}

		}
		result.value = value;
		result.peak = peak;
        result.trough = trough;

	}

	double get_win_percent() {
		return static_cast<double>(win) / static_cast<double>(no_draw);
	}

	double get_calmar() {
		if (result.value == 0)
			get_max_drawdown();
		double max_drawdown = result.value;
		double abs_return = pnl.back() - pnl.front();
		double yrs = static_cast<double>(pnl.size() - 1) / 365;   //索引是连续的日期，可以等价表示

		return abs_return / (max_drawdown * yrs);
	}


public:

	
	EvaluatePNL(std::vector<double> pnl, std::vector<std::string> dates,int yr_dates = 250) {
		this->pnl = pnl;
		this->dates = dates;
        this->yr_dates = yr_dates;
		init();
	}
	~EvaluatePNL() {}

	void test_pipline() {

		double rt = get_return();
		double vol = get_std();
		double sharp = get_sharp();
		double win_pct = get_win_percent();
		get_max_drawdown();
		double max_dd = result.value;
		double calmar = get_calmar();

		std::string dd_start = date_to_format(dates[result.peak]);
		std::string dd_end = date_to_format(dates[result.trough]);

		std::ios_base::fmtflags old_flags = std::cout.flags();
		std::streamsize old_precision = std::cout.precision();

		std::cout << std::fixed
			<< std::setprecision(2) << rt * 100.0 << " & "
			<< std::setprecision(2) << vol * 100.0 << " & "
			<< std::setprecision(3) << sharp << " & "
			<< std::setprecision(3) << calmar << " & "
			<< std::setprecision(2) << win_pct * 100.0 << " & "
			<< std::setprecision(2) << result.value * 100.0 << " & "
			<< dd_start << " & "
			<< dd_end << '\n'<<std::endl;

		std::cout.flags(old_flags);
		std::cout.precision(old_precision);
	}
};



class MVO {
private:
	int window;
	int keep;
	DataFrame df_return;
	std::vector<double> init_weight;
	int risk_averse;
	bool ewm;
	std::vector<std::string> col_names;
	DataFrame weight;
	std::vector<double> weight_return;


	DataFrame norm_preprocess(const DataFrame& df_return, int w = 120, int n_sigma = 3) {
		
		DataFrame df_new_return = df_return;
		//C++中循环是编译后的循环，不像python中相比向量化慢很多
		//使用DataFrame的切片方法只能以列为单位，多了row×col的拷贝DataFrame的开销，所以相比之下选择遍历的方法

		const std::size_t rows = df_return.shape().first;
		const std::size_t cols = df_return.shape().second;
		const std::size_t window = static_cast<std::size_t>(w);

		for (std::size_t i = window; i < rows; ++i) {
			for (std::size_t c = 0; c < cols; ++c) {
				
				auto& col = df_new_return.get_column<double>(c);

				double mean = df_mean(col,i - window, i);
				double stdv = df_stdv(col,i - window, i);

				double upper = mean + n_sigma * stdv;
				double lower = mean - n_sigma * stdv;

				if (col[i] > upper) {
					col[i] = upper;
				}
				else if (col[i] < lower) {
					col[i] = lower;
				}
			}
		}

		return df_new_return;
	}


	std::vector<double> get_daily_div_weight(const DataFrame& w_return ,const std::vector<double>& last_weight_value) {

		DivOptData div_opt_data = get_div_data(w_return, ewm,col_names,window);
		return solve_max_div(div_opt_data,last_weight_value); 

	}


	std::vector<double> get_daily_mvo_weight(const DataFrame& w_return, const std::vector<double>& last_weight_value) {

		MvoOptData mvo_opt_data = get_mvo_data(w_return, ewm, col_names, window, risk_averse);
		return solve_mvo(mvo_opt_data,last_weight_value);  
	}


	DataFrame get_weight(){

		//初始化子策略权重
		DataFrame df_weight;
		const auto& index = df_return.get_index();
		df_weight.load_index(index.begin(), index.end());

		int r = df_return.shape().first;
		int c = df_return.shape().second;

		std::vector<double> col;
		col.reserve(r);
		for (int i = 0; i < c; i++)
		{
			col.clear();
			for (int j = 0; j < r; j++)
			{
				col.push_back(init_weight[i]);
			}
			df_weight.load_column(col_names[i].c_str(), std::move(col));
		}
		//初始化完成

		DataFrame processed_return = norm_preprocess(df_return, window);

		for (int i = 0; i < r; i++)
		{
			if (i >= window) {
				if((i-window)%keep==0){
					//调仓日
					
					//相当与pandas中的 df.iloc[i-window : i]
					DataFrame w_return = processed_return.get_data_by_loc<double>(hmdf::Index2D<long>{static_cast<long>(i - window), static_cast<long>(i)}, hmdf::inclusiveness::begin);
					w_return = roll_sum(keep, w_return, col_names);
					std::vector<double> daily_weight;
					if (risk_averse != None) {
						daily_weight = get_daily_mvo_weight(w_return, df_iloc(i - 1, df_weight));
					}
					else {
						daily_weight = get_daily_div_weight(w_return, df_iloc(i-1,df_weight));
					}
					df_modify(i, df_weight, daily_weight);
				}

				else {
					std::vector<double> weight_values = df_iloc(i-1,df_weight);
					df_modify(i, df_weight, weight_values);
				}
			}
		}

		return df_weight;
	}




public:
	MVO(int w, int k, DataFrame df, std::vector<double> iw, int ra, bool e, std::vector<std::string> cn) {
		window = w;
		keep = k;
		df_return = df;
		init_weight = iw;
		risk_averse = ra;
		ewm = e;
		col_names = cn;
	}
	~MVO() {}

	void run() {
		weight = get_weight();
		weight_return = df_row_sum(df_multiply(weight, df_return, col_names));
	}

	const std::vector<double>& get_weight_return() {
		return weight_return;
	}

};

int main(int argc, char* argv[]) {

	//计时开头
	auto start = std::chrono::steady_clock::now();

	/*------------------------  测试---------------------------*/

	//读取函数
	if (argc > 1 && std::string(argv[1]) == "test_read_xls") {
		test_read_xls();
		return 0;
	}


	/*----------------------------------------------------------*/

	std::vector<std::string> col_names;
	DataFrame df = read_xls("data.xls",col_names);  
	std::vector<std::string> dates = df.get_index();

	DataFrame df_return = diff(1, df, col_names); //差分,函数声明与实现在Utils.h/cpp中

	std::vector<double> init_weight = { 0.089, 0.1025, 0.0635, 0.0645, 0.2572, 0.1655, 0.1272, 0.1306 };

	int window = 60;
	int keep = 15;


	//为了输出的顺序正确，不能使用map
	std::vector<std::pair<std::string, int>> risk_averses = {
	{"最大分散", None},   //None定义为很大的负数
	{"最大目标收益率", 0},
	{"风险厌恶-20", 20}
	};

	std::map<std::string, bool> ewms = {
		{"等权重加权", false},
		{"指数权重加权",true}
	};

	for (const auto& [risk,ra] : risk_averses) {
		for (const auto& [ewm, e] : ewms) {
			std::cout << "回看" << window << "日,保持" << keep << "日" << std::endl;
			std::cout << risk << "," << ewm << "..." << std::endl;
			MVO portfolio = MVO(window, keep, df_return, init_weight, ra, e, col_names);
			portfolio.run();
			std::cout << "技术指标: " << std::endl;

			std::vector<double> weight_return = portfolio.get_weight_return();
			std::vector<double> cumsum(weight_return.size());
			std::partial_sum(weight_return.begin(), weight_return.end(), cumsum.begin());

			for (auto& v : cumsum)
			{
				v += 1;
			}
			EvaluatePNL(cumsum, dates).test_pipline();
		}
	}
	
	std::cout << "初始权重，基准组合技术指标：" << std::endl;

	const long rows = df_return.shape().first;
	const long cols = static_cast<long>(col_names.size());

	std::vector<double> base_return(rows, 0.0);
	for (long c = 0; c < cols; ++c) {
		const auto& col = df_return.get_column<double>(c);
		for (long r = 0; r < rows; ++r) {
			base_return[r] += col[r] * init_weight[c];
		}
	}

	std::vector<double> base_cumsum(rows);
	std::partial_sum(base_return.begin(), base_return.end(), base_cumsum.begin());
	for (auto& v : base_cumsum) v += 1.0;

	EvaluatePNL(base_cumsum, dates).test_pipline();



	// 计时结尾
	auto end = std::chrono::steady_clock::now();
	std::cout << "Elapsed: "<< std::chrono::duration<double>(end - start).count()<< " s" << std::endl;
	return 0;
}



