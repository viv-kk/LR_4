#include <iostream>
#include <vector>
#include <thread>
#include <mutex>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <fstream>
#include <string>
#include <random>
#include <algorithm>
#include <regex>
#include <limits>

using namespace std;
using namespace std::chrono;

struct Product {
    string code; 
    int quantity;  
    double price;  
    
    string to_string() const {
        stringstream ss;
        ss << fixed << setprecision(2);
        ss << "Код: " << setw(15) << left << code 
           << " | Количество: " << setw(6) << quantity 
           << " | Цена: " << setw(10) << price << " RUB" 
           << " | Всего: " << setw(12) << quantity * price << " RUB";
        return ss.str();
    }
    
    double total_cost() const {
        return quantity * price;
    }
};

void do_work() {//нагрузка
    volatile double result = 0.0;
    for (int j = 0; j < 1000; j++) {
        result += sin(j * 0.01) * cos(j * 0.01);
    }
}

vector<Product> read_products_from_file(const string& filename, int& lines_processed) {
    vector<Product> products;
    ifstream file(filename);
    lines_processed = 0;
    
    if (!file.is_open()) {
        cout << "Файл " << filename << " не существует." << endl;
        return products;
    }
    
    cout << "Чтение данных из файла " << filename << "..." << endl;
    
    string line;
    int valid_count = 0;
    
    while (getline(file, line)) {
        lines_processed++;
        stringstream ss(line);
        Product product;
        
        string code_str, quantity_str, price_str;
        
        if (getline(ss, code_str, ';') && 
            getline(ss, quantity_str, ';') && 
            getline(ss, price_str)) {
            
            product.code = code_str;
            try {
                product.quantity = stoi(quantity_str);
                product.price = stod(price_str);
                products.push_back(product);
                valid_count++;
            } catch (...) {
            }
        }
        
        if (lines_processed % 10000 == 0) {
            cout << "  Прочитано " << lines_processed << " строк..." << endl;
        }
    }
    
    file.close();
    
    if (lines_processed > 0) {
        cout << "Обработано " << lines_processed << " строк." << endl;
        cout << "Успешно прочитано " << valid_count << " продуктов." << endl;
    }
    
    return products;
}


void generate_products_to_file(const string& filename, int data_size) {
    cout << "Генерация " << data_size << " продуктов в файл " << filename << "..." << endl;
    
    ofstream file(filename);
    if (!file.is_open()) {
        cerr << "Ошибка: не удалось создать файл " << filename << endl;
        return;
    }
    
    mt19937 gen(12345);
    vector<string> pattern_names = {
        "ABC-\\d{3}-XYZ",
        "PROD-\\d{4}",
        "ITEM-[A-Z]{2}-\\d{3}",
        "TEST\\d{5}",
        "SPECIAL-[A-Z]{3}",
        "OLD-STOCK-\\d{2}",
        "NEW-202[0-4]-\\d{3}"
    };
    
    uniform_int_distribution<int> pattern_dist(0, pattern_names.size() - 1);
    uniform_int_distribution<int> quantity_dist(1, 1000);
    uniform_real_distribution<double> price_dist(10.0, 5000.0);
    uniform_int_distribution<int> num_dist(100, 999);
    uniform_int_distribution<int> char_dist(65, 90);
    uniform_int_distribution<int> year_dist(2020, 2024);
    
    for (int i = 0; i < data_size; i++) {
        string code;
        string pattern_name = pattern_names[pattern_dist(gen)];
        
        if (pattern_name == "ABC-\\d{3}-XYZ") {
            code = "ABC-" + to_string(num_dist(gen)) + "-XYZ";
        }
        else if (pattern_name == "PROD-\\d{4}") {
            code = "PROD-" + to_string(1000 + num_dist(gen) % 9000);
        }
        else if (pattern_name == "ITEM-[A-Z]{2}-\\d{3}") {
            char c1 = char_dist(gen);
            char c2 = char_dist(gen);
            code = "ITEM-" + string(1, c1) + string(1, c2) + "-" + to_string(num_dist(gen));
        }
        else if (pattern_name == "TEST\\d{5}") {
            code = "TEST" + to_string(10000 + num_dist(gen) % 90000);
        }
        else if (pattern_name == "SPECIAL-[A-Z]{3}") {
            char c1 = char_dist(gen);
            char c2 = char_dist(gen);
            char c3 = char_dist(gen);
            code = "SPECIAL-" + string(1, c1) + string(1, c2) + string(1, c3);
        }
        else if (pattern_name == "OLD-STOCK-\\d{2}") {
            code = "OLD-STOCK-" + to_string(10 + num_dist(gen) % 90);
        }
        else if (pattern_name == "NEW-202[0-4]-\\d{3}") {
            int year = year_dist(gen);
            code = "NEW-" + to_string(year) + "-" + to_string(1 + num_dist(gen) % 999);
        }
        
        int quantity = quantity_dist(gen);
        double price = price_dist(gen);
        
        file << code << ";" << quantity << ";" << fixed << setprecision(2) << price << endl;
        
        if (data_size > 100000 && i % 100000 == 0 && i > 0) {
            cout << "  Сгенерировано " << i << " продуктов..." << endl;
        }
    }
    
    file.close();
    cout << "Файл сгенерирован: " << filename << " (" << data_size << " продуктов)" << endl;
}

double process_single_thread(const vector<Product>& products, const string& pattern_regex) {
    double total = 0.0;
    
    try {
        regex pattern(pattern_regex);
        
        for (const auto& product : products) {//все данные в 1 потоке
            do_work();
            
            if (regex_match(product.code, pattern)) {//рег выражение соответствует ли
                total += product.total_cost();//сум стоимость
            }
        }
    } catch (const regex_error& e) {
        cerr << "Regex error: " << e.what() << endl;
    }
    
    return total;
}

void process_chunk(const vector<Product>& products, const regex& pattern, 
                   int start, int end, double& partial_sum) {
    double local_sum = 0.0;
    
    for (int i = start; i < end && i < products.size(); i++) {//часть данных в потоке
        do_work();
        
        const auto& product = products[i];
        if (regex_match(product.code, pattern)) {
            local_sum += product.total_cost();
        }
    }
    
    partial_sum = local_sum;
}

double process_multi_thread(const vector<Product>& products,
                           const string& pattern_regex,
                           int num_threads) {
    
    if (num_threads <= 1) {
        return process_single_thread(products, pattern_regex);
    }
    
    vector<thread> threads;
    vector<double> partial_sums(num_threads, 0.0);//частичтые суммы
    size_t chunk_size = products.size() / num_threads;//блок потока
    
    regex pattern;
    try {
        pattern = regex(pattern_regex);
    } catch (const regex_error& e) {
        cerr << "Regex error: " << e.what() << endl;
        return 0.0;
    }
    
    for (int i = 0; i < num_threads; i++) {//запуск и создание потоков
        size_t start = i * chunk_size;
        size_t end = (i == num_threads - 1) ? products.size() : start + chunk_size;
        threads.emplace_back(process_chunk, cref(products), cref(pattern), 
                            start, end, ref(partial_sums[i]));
    }
    
    for (auto& t : threads) {//завершение
        t.join();
    }
    
    double total = 0.0;
    for (double sum : partial_sums) {
        total += sum;
    }
    
    return total;
}

int input_integer(const string& prompt, int min_value, int max_value) {
    int value;
    while (true) {
        cout << prompt;
        if (!(cin >> value)) {
            cout << "Ошибка! Введите целое число." << endl;
            cin.clear();
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
            continue;
        }
        if (value < min_value || value > max_value) {
            cout << "Ошибка! Значение должно быть от " << min_value << " до " << max_value << "." << endl;
            continue;
        }
        break;
    }
    return value;
}

void print_sample_products(const vector<Product>& products, int sample_size = 10) {
    cout << "Примеры продуктов (первые " << sample_size << "):" << endl;
    cout << string(80, '-') << endl;
    
    for (int i = 0; i < min(sample_size, (int)products.size()); i++) {
        cout << products[i].to_string() << endl;
    }
    cout << string(80, '-') << endl;
}


int main() {
    int num_threads;
    num_threads = input_integer("Введите количество потоков (1-16): ", 1, 16);
    
    cout << "\n=== ЧТЕНИЕ ФАЙЛА ===" << endl;
    string filename;
    cout << "Введите имя файла: ";
    cin >> filename;
    
    cout << "\n=== ЧТЕНИЕ/СОЗДАНИЕ ФАЙЛА ДАННЫХ ===" << endl;
    cout << "Файл: " << filename << endl;
    
    int lines_processed = 0;
    vector<Product> products = read_products_from_file(filename, lines_processed);
    
    if (lines_processed == 0) {
        cout << "\nФайл не существует или пустой." << endl;
        int data_size = input_integer("Введите количество продуктов для генерации (1000-10000000): ", 100, 10000000);
        
        generate_products_to_file(filename, data_size);
        
        products = read_products_from_file(filename, lines_processed);
        
        if (products.empty()) {
            cerr << "Критическая ошибка: не удалось сгенерировать/прочитать данные." << endl;
            return 1;
        }
    } else {
        cout << "\nФайл успешно прочитан." << endl;
    }
    
    int data_size = products.size();
    cout << "Примеры паттернов (вводите БЕЗ двойных обратных слешей):" << endl;
    cout << "  ABC-\\d{3}-XYZ     - для поиска товаров с кодом ABC-123-XYZ" << endl;
    cout << "  PROD-\\d{4}        - для поиска товаров с кодом PROD-1234" << endl;
    cout << "  TEST\\d{5}         - для поиска товаров с кодом TEST12345" << endl;
    cout << "  ITEM-[A-Z]{2}-\\d{3} - для поиска товаров с кодом ITEM-AB-123" << endl;
    cout << "  SPECIAL-[A-Z]{3}   - для поиска товаров с кодом SPECIAL-ABC" << endl;
    cout << "  .*                 - для поиска всех товаров" << endl;
    cout << "  ABC.*              - для поиска товаров, начинающихся на ABC" << endl;
    
    string pattern_regex;
    cout << "Введите регулярное выражение для поиска: ";
    cin >> pattern_regex;
    
    cout << "\n=== ПАРАМЕТРЫ ЗАПУСКА ===" << endl;
    cout << "Имя файла: " << filename << endl;
    cout << "Размер массива данных: " << data_size << endl;
    cout << "Количество потоков: " << num_threads << endl;
    cout << "Паттерн поиска: " << pattern_regex << endl;
    cout << endl;
    
    print_sample_products(products, 8);
    
    cout << "\nОДНОПОТОЧНАЯ ОБРАБОТКА" << endl;
    auto start_single = high_resolution_clock::now();
    
    double result_single = process_single_thread(products, pattern_regex);
    
    auto end_single = high_resolution_clock::now();
    auto duration_single = duration_cast<microseconds>(end_single - start_single);
    
    cout << "Завершено." << endl;
    cout << "Общая стоимость: " << fixed << setprecision(2) << result_single << " RUB" << endl;
    cout << "Время: " << duration_single.count() << " мкс" << endl << endl;
    
    cout << "\nМНОГОПОТОЧНАЯ ОБРАБОТКА (" << num_threads << " потоков)" << endl;
    
    auto start_multi = high_resolution_clock::now();
    
    double result_multi = process_multi_thread(products, pattern_regex, num_threads);
    
    auto end_multi = high_resolution_clock::now();
    auto duration_multi = duration_cast<microseconds>(end_multi - start_multi);
    
    cout << "Завершено." << endl;
    cout << "Общая стоимость: " << fixed << setprecision(2) << result_multi << " RUB" << endl;
    cout << "Время: " << duration_multi.count() << " мкс" << endl << endl;
    
    cout << "\nРЕЗУЛЬТАТЫ ОБРАБОТКИ" << endl;
    
    cout << "Время однопоточной обработки: " << duration_single.count() << " мкс" << endl;
    cout << "Время многопоточной обработки: " << duration_multi.count() << " мкс" << endl;
    
    if (duration_single.count() > 0 && duration_multi.count() > 0) {//ускорение
        double speedup = static_cast<double>(duration_single.count()) / duration_multi.count();
        double efficiency = (speedup / num_threads) * 100;
        
        cout << fixed << setprecision(2);
        cout << "Ускорение: " << speedup << "x" << endl;
        cout << "Эффективность: " << efficiency << "%" << endl;
    } else {
        cout << "Ускорение: невозможно вычислить" << endl;
    }
    
    cout << endl;
    
    cout << "ПРОВЕРКА КОРРЕКТНОСТИ" << endl;
    double diff = abs(result_single - result_multi);
    if (diff < 0.01) {
        cout << "Результаты однопоточной и многопоточной обработки совпадают." << endl;
        cout << "  Различие: " << scientific << setprecision(2) << diff << " RUB" << endl;
    } else {
        cout << "Ошибка: результаты не совпадают!" << endl;
        cout << fixed << setprecision(2);
        cout << "  Однопоточная обработка: " << result_single << " RUB" << endl;
        cout << "  Многопоточная обработка: " << result_multi << " RUB" << endl;
    }
    
    return 0;
}