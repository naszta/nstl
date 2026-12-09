#include "server.hpp"
#include "config.hpp"
#include "rate_limit.hpp"
#include "saver.hpp"
#include "stats.hpp"

#include <nstl/exception.hpp>
#include <nstl/global_init.hpp>
#include <nstl/logger.hpp>
#include <nstl/log_rotate.hpp>
#include <nstl/version.hpp>
#include <nstl/signal_barrier.hpp>

#include <boost/program_options.hpp>

#include <iostream>
#include <string_view>
#include <cstdlib>

namespace po = boost::program_options;

int main(int argc_, char** argv_)
{
    bool verbose = false;
    bool show_help = false;
    bool show_version = false;
    bool json_log = false;
    std::string config_file;
    std::string log_file;

    po::options_description desc("Allowed options");
    desc.add_options()("config,c", po::value(&config_file)->required(), "config file path")
        ("logfile,l", po::value(&log_file), "log file (if not set: stdout)")
        ("verbose,v", po::bool_switch(&verbose)->implicit_value(true), "Verbose logs")
        ("help,h", po::bool_switch(&show_help)->implicit_value(true), "Show help")
        ("version", po::bool_switch(&show_version)->implicit_value(true), "Show version")
        ("json,j", po::bool_switch(&json_log)->implicit_value(true), "json logging");
    po::variables_map vm;
    try
    {
        po::store(po::parse_command_line(argc_, argv_, desc), vm);
        po::notify(vm);
    }
    catch (const std::exception& exc_)
    {
        std::cerr << "Failed argument processing:\n" << exc_.what() << "\n" << std::endl;
        std::cout << desc << std::endl;
        return EXIT_FAILURE;
    }
    if (show_help)
    {
        std::cout << desc << std::endl;
        return EXIT_FAILURE;
    }
    if (show_version)
    {
        std::cout << "Version: " << nstl::version() << std::endl;
        return EXIT_SUCCESS;
    }

    const auto config = nstl::realip::parse_file(config_file);
    const nstl::global_init instance{ true };
    nstl::log::set_json_logging(json_log);
    const auto level = verbose ? nstl::log::level::Debug : nstl::log::level::Info;
    nstl::log_rotate(log_file);
    const auto logger = log_file.empty() ? nstl::log::Logger{ level } : nstl::log::Logger{ log_file, level };
    auto saver = config.data.empty() ? nullptr : std::make_shared<nstl::realip::saver>(config.data);

    NSTL_INFO("Binary version: " << nstl::version());

    std::shared_ptr<nstl::realip::rate_limit> limiter;
    if (0 < config.ticks && std::chrono::milliseconds::zero() < config.tick_period)
    {
        limiter = std::make_shared<nstl::realip::rate_limit>(config.ticks, config.tick_period);
    }

    nstl::realip::server srv{ config.port, config.listen, std::move(saver), std::move(limiter) };
    const auto stats = srv.get_stats();
    nstl::SignalBarrier barrier;
    for (auto value = barrier.wait_for(config.log_period); !value; value = barrier.wait_for(config.log_period))
    {
        NSTL_INFO("stats " << *stats << " messages processed");
    }
    return EXIT_SUCCESS;
}
