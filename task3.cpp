#include <iostream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <vector>
#include <random>
#include <iomanip>
#include <atomic>
#include <algorithm>

using namespace std;
using namespace std::chrono;

enum class Priority {
    READERS_PRIORITY,
    WRITERS_PRIORITY,
    NO_PRIORITY
};

class ReadersWriters {
private:
    mutex mtx;
    condition_variable cv_readers;//ожидание читателей
    condition_variable cv_writers;//ожиданиеписателей
    
    int active_readers;
    int waiting_readers;
    int active_writers;
    int waiting_writers;
    
    Priority priority;//приоритет сейчвс
    
    atomic<int> total_reads;//всего запросов на чтение
    atomic<int> total_writes;//всего запросов на запись
    atomic<int> reads_completed;//сколько успешных чтений
    atomic<int> writes_completed;//сколько успешных записей
    
    vector<int> shared_data;///данные для работы
    int data_size;
    
public:
    ReadersWriters(int size, Priority p = Priority::NO_PRIORITY)//консттруктор
        : active_readers(0), waiting_readers(0),
          active_writers(0), waiting_writers(0),
          priority(p), total_reads(0), total_writes(0),
          reads_completed(0), writes_completed(0),
          data_size(size), shared_data(size, 0) {
        
        for (int i = 0; i < size; i++) {
            shared_data[i] = i + 1;
        }
        
        cout << "\nИнициализация системы читатели-писатели" << endl;
        cout << "Размер данных: " << size << endl;
        cout << "Приоритет: ";
        switch(priority) {
            case Priority::READERS_PRIORITY: cout << "читатели"; break;
            case Priority::WRITERS_PRIORITY: cout << "писатели"; break;
            case Priority::NO_PRIORITY: cout << "без приоритета"; break;
        }
        cout << endl;
    }
    
    void start_reading(int reader_id) {
        unique_lock<mutex> lock(mtx);//блок мьютекса
        total_reads++;
        waiting_readers++;
        
        switch(priority) {//ожидание доступа исходя из приоритета
            case Priority::READERS_PRIORITY://приоритет читателей
                while (active_writers > 0) {//читатели ждуь пока есть активные писатели
                    cv_readers.wait(lock);//убираем мьютекс  и ожидание 
                }
                break;
                
            case Priority::WRITERS_PRIORITY://приоритет писателей
                while (active_writers > 0 || waiting_writers > 0) {//читатели ждут если активные или ждущие писатели
                    cv_readers.wait(lock);
                }
                break;
                
            case Priority::NO_PRIORITY://нет приоритета
                while (active_writers > 0) {//читатели ждут только активных писателей
                    cv_readers.wait(lock);
                }
                break;
        }
        //читатель получил доступ
        waiting_readers--;
        active_readers++;
        
        lock.unlock();//читатели могут одновременно после разблока мьютекса
        
        read_data(reader_id);
        
        lock.lock();//блок для обновления состояния
        active_readers--;//читатель дочитал
        
        if (active_readers == 0 && waiting_writers > 0) {//если есть писатели в ожидании то пропускаем 1
            cv_writers.notify_one();
        }
        
        reads_completed++;
    }
    
    void start_writing(int writer_id) {
        unique_lock<mutex> lock(mtx);
        total_writes++;
        waiting_writers++;
        
        // Ожидание доступа для записи
        switch(priority) {
            case Priority::READERS_PRIORITY:
                while (active_readers > 0 || active_writers > 0) {//писатели ждут пока нет активных читателей
                    cv_writers.wait(lock);
                }
                break; 
            case Priority::WRITERS_PRIORITY:
                while (active_writers > 0) {//писатели ждут только других писателей
                    cv_writers.wait(lock);
                }
                break;
            case Priority::NO_PRIORITY:
                while (active_readers > 0 || active_writers > 0) {//писатели ждут пока нет активных читателей и писателей
                    cv_writers.wait(lock);
                }
                break;
        }
        
        waiting_writers--;
        active_writers = 1;
        
        lock.unlock();
        write_data(writer_id);//запись данных
        
        lock.lock();//обновление состояния
        active_writers = 0;//писатель записал
        //ждущие потоки
        if (priority == Priority::READERS_PRIORITY) {
            if (waiting_readers > 0) {
                cv_readers.notify_all();//читатели
            } else if (waiting_writers > 0) {
                cv_writers.notify_one();//писатели
            }
        } else if (priority == Priority::WRITERS_PRIORITY) {
            if (waiting_writers > 0) {
                cv_writers.notify_one();//писателей
            } else if (waiting_readers > 0) {
                cv_readers.notify_all();//читателей
            }
        } else {
            if (waiting_writers > 0) {
                cv_writers.notify_one();//писателей
            } else if (waiting_readers > 0) {
                cv_readers.notify_all();//читателей
            }
        }
        
        writes_completed++;
    }
    
private:
    void read_data(int reader_id) {
        random_device rd;
        mt19937 gen(rd());
        uniform_int_distribution<int> sleep_dist(50, 200);//задержка
        uniform_int_distribution<int> index_dist(0, data_size - 1);
        
        int index = index_dist(gen);//рандомный индекс
        int value = shared_data[index];//читаем знач
        
        cout << "  Читатель " << reader_id << " читает элемент [" << index 
             << "] = " << value << endl;
        
        this_thread::sleep_for(milliseconds(sleep_dist(gen)));//задержка
    }
    
    void write_data(int writer_id) {
        random_device rd;
        mt19937 gen(rd());
        uniform_int_distribution<int> sleep_dist(100, 300);
        uniform_int_distribution<int> index_dist(0, data_size - 1);
        uniform_int_distribution<int> value_dist(1, 1000);
        
        int index = index_dist(gen);//ранд индекс
        int old_value = shared_data[index];//старое знач
        int new_value = value_dist(gen);//новое знач
        shared_data[index] = new_value;//сохраняем его
        
        cout << "  Писатель " << writer_id << " меняет [" << index << "]: " 
             << old_value << " -> " << new_value << endl;
        
        this_thread::sleep_for(milliseconds(sleep_dist(gen)));
    }
    
public:
    void run_simulation(int num_readers, int num_writers, int operations_per_thread) {
        vector<thread> readers;//потоки
        vector<thread> writers;
        
        auto reader_func = [this, operations_per_thread](int id) {
            for (int i = 0; i < operations_per_thread; i++) {
                start_reading(id);//чтение
                this_thread::sleep_for(milliseconds(50));//между операциями
            }
        };
        
        auto writer_func = [this, operations_per_thread](int id) {
            for (int i = 0; i < operations_per_thread; i++) {
                start_writing(id);
                this_thread::sleep_for(milliseconds(100));
            }
        };
                
        for (int i = 0; i < num_readers; i++) {//поток читателей
            readers.emplace_back(reader_func, i);
        }
        
        for (int i = 0; i < num_writers; i++) {//поток писателей
            writers.emplace_back(writer_func, i);
        }
        
        for (auto& reader : readers) {//ждем завершения всех потоков-читателей
            reader.join();//блок текущего потока до завершения reader
        }
        for (auto& writer : writers) {//ждем завершения всех потоков-писателей
            writer.join();//блок текущего потока до завершения writer
        }
    }
    
    void print_statistics() const {
        cout << "         Статистика выполнения" << endl;
        
        cout << "Приоритет: ";
        switch(priority) {
            case Priority::READERS_PRIORITY: cout << "читатели"; break;
            case Priority::WRITERS_PRIORITY: cout << "писатели"; break;
            case Priority::NO_PRIORITY: cout << "без приоритета"; break;
        }
        cout << endl;
        
        cout << "\nЗапросов на чтение: " << total_reads.load() << endl;
        cout << "Запросов на запись: " << total_writes.load() << endl;
        cout << "Чтений выполнено: " << reads_completed.load() << endl;
        cout << "Записей выполнено: " << writes_completed.load() << endl;
        
        cout << "\nТекущее состояние данных:" << endl;
        cout << "  ";
        for (int i = 0; i < min(10, data_size); i++) {
            cout << shared_data[i] << " ";
        }
        if (data_size > 10) cout << "...";
        cout << endl;
    }
};


void demonstrate_readers_writers(Priority priority) {
    cout << "  читатели-писатели ";
    cout << endl;
    switch(priority) {
        case Priority::READERS_PRIORITY: 
            cout << "(приоритет читателей)"; 
            break;
        case Priority::WRITERS_PRIORITY: 
            cout << "(приоритет писателей)"; 
            break;
        case Priority::NO_PRIORITY: 
            cout << "(без приоритета)"; 
            break;
    }
    cout << endl;
    
    const int DATA_SIZE = 20;
    const int NUM_READERS = 5;
    const int NUM_WRITERS = 3;
    const int OPERATIONS_PER_THREAD = 4;
    
    ReadersWriters rw(DATA_SIZE, priority);
    
    auto start = high_resolution_clock::now();//время начала
    rw.run_simulation(NUM_READERS, NUM_WRITERS, OPERATIONS_PER_THREAD);//симуляция
    auto end = high_resolution_clock::now();
    
    rw.print_statistics();
    
    auto duration = duration_cast<milliseconds>(end - start);
    cout << "\nОбщее время выполнения: " << duration.count() << " мс" << endl;
}

void compare_priorities() {
    cout << "\n" << string(70, '=') << endl;
    cout << "      Сравнение приоритетов" << endl;
    cout << string(70, '=') << endl;
    
    const int DATA_SIZE = 15;
    const int NUM_READERS = 4;
    const int NUM_WRITERS = 4;
    const int OPERATIONS_PER_THREAD = 3;
    
    {//тест приоритета читателей
        ReadersWriters rw(DATA_SIZE, Priority::READERS_PRIORITY);
        auto start = high_resolution_clock::now();
        rw.run_simulation(NUM_READERS, NUM_WRITERS, OPERATIONS_PER_THREAD);
        auto end = high_resolution_clock::now();
        
        cout << "\n1 приоритет читателей:" << endl;
        cout << "   Время выполнения: " 
             << duration_cast<milliseconds>(end - start).count() << " мс" << endl;
    }
    
    {//тест приоритета писателей
        ReadersWriters rw(DATA_SIZE, Priority::WRITERS_PRIORITY);
        auto start = high_resolution_clock::now();
        rw.run_simulation(NUM_READERS, NUM_WRITERS, OPERATIONS_PER_THREAD);
        auto end = high_resolution_clock::now();
        
        cout << "2 приоритет писателей:" << endl;
        cout << "   Время выполнения: " 
             << duration_cast<milliseconds>(end - start).count() << " мс" << endl;
    }

    {//тест приоритета нет
        ReadersWriters rw(DATA_SIZE, Priority::NO_PRIORITY);
        auto start = high_resolution_clock::now();
        rw.run_simulation(NUM_READERS, NUM_WRITERS, OPERATIONS_PER_THREAD);
        auto end = high_resolution_clock::now();
        
        cout << "3 без приоритета:" << endl;
        cout << "   Время выполнения: " 
             << duration_cast<milliseconds>(end - start).count() << " мс" << endl;
    }
    
}

int main() {
    try {
        demonstrate_readers_writers(Priority::READERS_PRIORITY);
        demonstrate_readers_writers(Priority::WRITERS_PRIORITY);
        demonstrate_readers_writers(Priority::NO_PRIORITY);
        
        compare_priorities();
        
        cout << "\n" << string(50, '=') << endl;
        cout << "       Программа завершена" << endl;
        cout << string(50, '=') << endl;
        
    } catch (const exception& e) {
        cout << "\nОшибка: " << e.what() << endl;
        return 1;
    }
    
    return 0;
}